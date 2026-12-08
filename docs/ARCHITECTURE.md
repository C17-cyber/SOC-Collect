# Architecture de SOC-Collect

> Responsable : **Marwan**. Lecture recommandée avant toute modification du code.

## 1. Vue d'ensemble

Le serveur suit le modèle **un thread par client** demandé par le sujet. Le thread principal ne fait que `accept()`, le contrôle de capacité et la création du thread (EX-03). Chaque session vit dans son propre thread, avec son propre tampon de lecture : les sessions sont isolées les unes des autres. Seules trois ressources sont partagées, chacune protégée par **son** mutex.

```mermaid
flowchart LR
    subgraph Sondes
        S1[IDS] & S2[Pare-feu] & S3[Antivirus]
    end
    subgraph serveur.c
        M["Thread principal<br/>accept() + check-then-act"]
        T1["gerer_client #1"] & T2["gerer_client #2"] & Tn["gerer_client #n"]
    end
    subgraph Ressources partagées
        C[("verrou_clients<br/>nb_clients, table IP")]
        E[("verrou_etat<br/>id, compteurs, anneau LAST")]
        J[("verrou_journal<br/>soc.log + stderr")]
    end
    S1 & S2 & S3 -->|TCP :7000| M
    M -->|pthread_create + detach| T1 & T2 & Tn
    M -. BUSY si plein .-> S3
    M --> C
    T1 & T2 & Tn --> E & J
    T1 & T2 & Tn -->|fin de session| C
```

## 2. Découpage en modules (sujet, 2.1)

| Fichier | Rôle | Dépend de | Responsable |
|---|---|---|---|
| `commun.h` | Constantes du protocole, `contexte_client_t` | — | Marwan |
| `serveur.c` | `main()`, socket d'écoute, boucle `accept()`, `gerer_client()`, signaux | tous | Marwan |
| `net_util.c/.h` | `envoyer_tout()`, `repondre()`, `lire_ligne()` : le flux TCP | `commun.h` | Marwan |
| `protocole.c/.h` | `traiter_commande()` : analyse et commandes métier | `etat`, `journal` | Samy |
| `etat.c/.h` | État partagé, ses deux mutex, ordre des verrous | `commun.h` | Samy (alertes), Marwan (places) |
| `journal.c/.h` | `journaliser()` thread-safe et neutralisé | `commun.h` | Joseph |
| `client.c` | Client interactif, mode `-frag` | `net_util` | Joseph |
| `tests/` | Tests unitaires, recette, TSan, capacité | binaires | Joseph (+ Samy, Marwan) |

**Contrat d'interface** (sujet, partie 5) : la frontière réseau ↔ métier est une seule fonction.

```c
typedef enum { ACTION_CONTINUER, ACTION_FERMER } action_t;
action_t traiter_commande(const contexte_client_t *ctx, const char *ligne,
                          char *reponse, size_t taille);
```

`protocole.c` ne connaît pas les sockets ; `serveur.c` ne connaît pas les commandes. `tests/test_protocole.c` teste le métier sans réseau (`make unit`).

## 3. Structures de données

| Structure | Où | Contenu | Durée de vie |
|---|---|---|---|
| `contexte_client_t` | tas (malloc par le thread principal) | `fd`, `adr` (IP:port), `id_session` | libérée par le thread à son point de sortie unique |
| `tampon_ligne_t` | pile du thread client | `buf[MAX_LIGNE]`, `len` | durée de la session |
| `stats_t` | `etat.c` (static) | `total`, `par_niveau[3]` | processus |
| `alerte_t anneau[10]` | `etat.c` (static) | id, date, niveau, source, adresse, message | processus (bonus LAST) |
| `compteur_ip_t table_ip[1024]` | `etat.c` (static) | IP, nombre de sessions | processus (bonus limite par IP) |

Aucune variable partagée n'est visible hors de son module (toutes `static`) : il est impossible d'y accéder sans passer par une fonction qui prend le bon verrou (EX-13).

## 4. Cycle de vie d'une connexion

```mermaid
stateDiagram-v2
    [*] --> Acceptee: accept()
    Acceptee --> Refusee: etat_reserver_place() != PLACE_OK
    Refusee --> [*]: BUSY + close() + journal (aucun thread)
    Acceptee --> Thread: malloc(ctx) + pthread_create + pthread_detach
    Thread --> Banniere: CONNECT journalisé, délais SO_RCVTIMEO/SO_SNDTIMEO
    Banniere --> Lecture: HELLO SOC-Collect v1
    Lecture --> Lecture: ligne -> traiter_commande -> envoyer_tout
    Lecture --> Lecture: ERR 413 (1er et 2e dépassement)
    Lecture --> Fin: QUIT / client ferme / 3e dépassement / timeout 60 s / erreur réseau
    Fin --> [*]: close(fd), DISCONNECT, free(ctx), etat_liberer_place()
```

Le label `fin:` de `gerer_client()` est le **seul** point de sortie (EX-12). Ordre des opérations et justification :

1. `close(ctx->fd)` : le descripteur est rendu ;
2. `journaliser(... "DISCONNECT cause=...")` : besoin de `ctx` (IP, session) ;
3. `free(ctx)` après avoir copié l'IP ;
4. `etat_liberer_place(ip)` **en dernier** : quand le compteur atteint 0, l'arrêt propre (bonus) peut fermer le journal sans qu'aucun thread n'écrive encore.

Échecs côté thread principal : si `malloc` ou `pthread_create` échoue, c'est le thread principal qui ferme la socket, libère le contexte et rend la place. Aucun thread n'est créé pour un client refusé.

## 5. Séquence client-serveur

```mermaid
sequenceDiagram
    autonumber
    participant S as Sonde
    participant P as Thread principal
    participant T as gerer_client
    participant E as etat.c
    participant J as journal.c
    S->>P: connect()
    P->>E: etat_reserver_place() [verrou_clients]
    E-->>P: PLACE_OK
    P->>T: pthread_create(ctx) + pthread_detach
    T->>J: CONNECT [verrou_journal]
    T->>S: HELLO SOC-Collect v1
    S->>T: ALERT CRIT edr-07 Ransomware
    T->>E: etat_enregistrer_alerte() [verrou_etat] -> id=1
    T->>J: [CRIT] ALERT id=1 ... [verrou_journal]
    T->>S: OK 1
    S->>T: QUIT
    T->>S: BYE
    T->>J: DISCONNECT cause=QUIT
    T->>E: etat_liberer_place() [verrou_clients]
```

## 6. Synchronisation

| Mutex | Protège | Pris par | Jamais pendant |
|---|---|---|---|
| `verrou_clients` | `nb_clients`, `table_ip`, `cond_sessions` | `etat_reserver_place`, `etat_liberer_place`, `etat_clients_actifs`, `etat_attendre_fin_sessions` | un appel réseau, un autre verrou |
| `verrou_etat` | `prochain_id`, `stats`, anneau LAST | `etat_enregistrer_alerte`, `etat_lire_stats`, `etat_dernieres_alertes` | un appel réseau, un autre verrou |
| `verrou_journal` | `FILE *` du journal, compteur d'échecs | `journaliser`, `journal_ouvrir/fermer` | un autre verrou |

```mermaid
flowchart LR
    A[verrou_clients] -->|ordre global si imbrication future| B[verrou_etat] --> C[verrou_journal]
    style A fill:#2a0008,stroke:#ff1f3d,color:#fff
    style B fill:#2a0008,stroke:#ff1f3d,color:#fff
    style C fill:#2a0008,stroke:#ff1f3d,color:#fff
```

**Règle appliquée partout : un seul verrou à la fois.** Chaque fonction de `etat.c` prend un verrou, copie ou modifie la mémoire, puis le relâche avant de retourner. `journaliser()` est appelée après le relâchement. L'interblocage est donc impossible (il faut au moins deux verrous tenus simultanément pour former un cycle). L'ordre global est malgré tout documenté en tête de `etat.h` (EX-14) pour encadrer une évolution future.

**Check-then-act** (EX-04) : le test `nb_clients >= max_clients` et l'incrément sont dans la même section critique de `etat_reserver_place()`. Le décrément est dans `etat_liberer_place()`, sous le même mutex, appelé une seule fois quelle que soit la cause de fin.

**Aucun appel bloquant sous verrou** (EX-13) : ni `recv`, ni `send`, ni `sleep`, ni écriture disque dans `etat.c`. Seul `journaliser()` écrit sur disque sous son propre verrou : c'est voulu (une ligne de journal ne doit pas être entrelacée) et la section critique ne contient que `fprintf` + `fflush`.

## 7. Gestion des erreurs

| Situation | Traitement |
|---|---|
| Argument invalide | `usage()` sur stderr, code 1, rien n'est créé (test C18) |
| `socket/setsockopt/bind/listen` | `perror()` puis sortie propre (socket fermée, journal fermé) |
| `accept` : `EINTR`, `ECONNABORTED`, `EPROTO` | on recommence |
| `accept` : `EMFILE`, `ENFILE`, `ENOBUFS`, `ENOMEM` | journalisé, pause de 100 ms (pas de boucle folle), on recommence |
| `malloc` / `pthread_create` échoue | socket fermée, place rendue, journalisé ; `BUSY` pour `pthread_create` |
| `send` échoue (`EPIPE`, `ECONNRESET`, délai) | fin de session (`cause=envoi impossible`) ; pas de SIGPIPE (EX-09) |
| `recv` : `EAGAIN` (délai SO_RCVTIMEO) | `ERR 408 TIMEOUT`, fin de session (EX-10) |
| Écriture du journal échoue | copie sur stderr, compteur d'échecs, signalement unique, le service continue |

## 8. Signaux

| Signal | Traitement |
|---|---|
| `SIGPIPE` | ignoré (`sigaction SIG_IGN`) **et** `MSG_NOSIGNAL` sur chaque `send()` : double protection, la seconde reste valable si un futur module réactive SIGPIPE ; sur macOS (sans `MSG_NOSIGNAL`) la première suffit |
| `SIGINT`, `SIGTERM` (bonus) | le gestionnaire écrit un `volatile sig_atomic_t` et appelle `shutdown()` sur la socket d'écoute (fonctions async-signal-safe). `accept()` se réveille même si le signal arrive juste avant l'appel. Le serveur n'accepte plus rien, attend la fin des sessions (au plus 65 s) puis ferme le journal. Les threads clients bloquent ces signaux (`pthread_sigmask`) |

## 9. Limites de l'architecture

- **Coût mémoire virtuelle** : chaque thread réserve 8 Mio de pile (`ulimit -s`) ; 200 clients = 1,6 Gio de VSZ (mesuré). La RSS reste faible (5 Mio), mais au-delà de quelques centaines de clients, un pool de threads avec file bornée ou `epoll` est préférable.
- **`SO_RCVTIMEO` est un délai par `recv()`**, pas par session : un client qui envoie 1 octet toutes les 59 s n'est jamais déconnecté (Slowloris lent). Correction possible : échéance absolue par ligne avec `poll()` et calcul du temps restant.
- **Pas de TLS ni d'authentification des sondes** : n'importe quel client du réseau peut émettre des alertes. Voir [SECURITY.md](SECURITY.md).
- **État en mémoire** : compteurs et tampon LAST sont perdus au redémarrage (le journal, lui, est persistant).
