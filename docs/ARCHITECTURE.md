# Architecture de SOC-Collect

> Responsable : **Marwan**. Ce document décrit le **socle réseau** (disponible) et les **points de jonction** avec les modules de Samy et Joseph (à développer). La conception interne de `etat.c` et `journal.c` appartient à leurs responsables, qui complètent les sections 6 et 7.

## 1. Vue d'ensemble

```mermaid
flowchart LR
    subgraph Sondes
        S1[IDS] & S2[Pare-feu] & S3[Antivirus]
    end
    subgraph Processus serveur
        M["Thread principal<br/>accept() + places (verrou_clients)"]
        T1[gerer_client #1] & T2[gerer_client #2] & Tn[gerer_client #n]
        N[net_util.c<br/>lire_ligne / envoyer_tout]
        P["protocole.c (Samy)<br/>traiter_commande"]
        E["etat.c (Samy)"]
        J["journal.c (Joseph)"]
    end
    S1 & S2 & S3 -->|TCP :7000| M
    M -->|pthread_create + detach| T1 & T2 & Tn
    T1 & T2 & Tn --> N
    T1 & T2 & Tn --> P
    P --> E
    M & T1 & T2 & Tn & P --> J
```

Tant que `protocole.c` et `journal.c` n'existent pas, `stubs/protocole_stub.c` et `stubs/journal_stub.c` les remplacent (voir [INTEGRATION.md](INTEGRATION.md)).

## 2. Découpage en modules (sujet, 2.1)

| Fichier | Rôle | Responsable | État |
|---|---|---|:-:|
| `commun.h` | constantes, `contexte_client_t`, `serveur_clients_actifs()` | Marwan | ✅ |
| `serveur.c` | `main`, socket d'écoute, `accept`, **contrôle de MAX_CLIENTS**, threads, signaux | Marwan | ✅ |
| `net_util.c/.h` | `lire_ligne`, `envoyer_tout`, `repondre` : tout le flux TCP | Marwan | ✅ |
| `protocole.h` | contrat `traiter_commande()` (imposé par le sujet) | interface | ✅ |
| `protocole.c` | analyse d'une ligne, commandes métier | Samy | 🛠️ |
| `etat.c/.h` | état partagé du thème, ses mutex, ses fonctions d'accès | Samy | 🛠️ |
| `journal.h` | contrat `journal_ouvrir`, `journal_fermer`, `journaliser` | interface | ✅ |
| `journal.c` | journalisation thread-safe | Joseph | 🛠️ |
| `client.c` | client interactif, mode `-frag` | Joseph | 🛠️ |
| `tests/scenario.sh` | recette T1..T10 | Joseph | 🛠️ |
| `tests/socle_reseau.sh` | tests du socle réseau R01..R14 | Marwan | ✅ |

Dépendances : `serveur.c` → `net_util`, `protocole.h`, `journal.h`. `protocole.c` ne connaît pas les sockets ; `serveur.c` ne connaît pas les commandes.

## 3. Contrats d'interface

| Fonction | Déclarée dans | Fournie par | Appelée par |
|---|---|---|---|
| `action_t traiter_commande(ctx, ligne, reponse, taille)` | `protocole.h` | Samy | `serveur.c` (`gerer_client`) |
| `int journal_ouvrir(chemin)`, `void journal_fermer(void)` | `journal.h` | Joseph | `serveur.c` (`main`) |
| `void journaliser(niveau, ctx, fmt, ...)` | `journal.h` | Joseph | tous les modules |
| `unsigned serveur_clients_actifs(void)` | `commun.h` | Marwan | `protocole.c` (champ `actifs` de STATS) |
| `int envoyer_tout(fd, buf, len)` | `net_util.h` | Marwan | `serveur.c`, `client.c` |

Ce que le socle garantit à `traiter_commande()` : la ligne est complète, sans `\n` ni `\r` final, sans octet nul, d'au plus 255 octets ; la réponse est envoyée intégralement avec `envoyer_tout()` ; `ACTION_FERMER` ferme la session après l'envoi.

## 4. Structures du socle

| Structure | Où | Contenu | Durée de vie |
|---|---|---|---|
| `contexte_client_t` | tas (`malloc` dans `main`) | `fd`, `sockaddr_in`, numéro de session | une session ; libéré par le thread |
| `tampon_ligne_t` | pile du thread | 256 octets + longueur | une session |
| `compteur_ip_t table_ip[1024]` | `serveur.c` (static) | IP, nombre de sessions | processus (bonus limite par IP) |
| `nb_clients`, `cond_sessions` | `serveur.c` (static) | sessions actives, attente de fin | processus |

## 5. Cycle de vie d'une connexion

```mermaid
stateDiagram-v2
    [*] --> Acceptee: accept()
    Acceptee --> Refusee: plein / limite IP
    Refusee --> [*]: BUSY, close, journal (aucun thread)
    Acceptee --> Session: malloc ctx + pthread_create + detach
    Session --> Session: ligne -> traiter_commande -> envoyer_tout
    Session --> Session: ERR 413 (1er, 2e)
    Session --> Fin: ACTION_FERMER, EOF, 3e ERR 413, TIMEOUT 60 s, erreur
    Fin --> [*]: close, DISCONNECT, free, place rendue
```

## 6. Synchronisation

| Mutex | Fichier | Protège | Responsable |
|---|---|---|---|
| `verrou_clients` (+ `cond_sessions`) | `serveur.c` | `nb_clients`, `table_ip` | Marwan ✅ |
| verrou(s) de l'état métier | `etat.c` | à définir | Samy 🛠️ |
| verrou du journal | `journal.c` | à définir | Joseph 🛠️ |

Règles du socle : chaque fonction de places prend `verrou_clients`, modifie la mémoire, puis le relâche ; aucun appel bloquant, aucun `journaliser()` et aucun autre verrou sous `verrou_clients`. L'**ordre global des verrous** (EX-14) est à rédiger par Samy en tête de `etat.h`, en tenant compte de `verrou_clients` et du verrou du journal.

## 7. Journalisation

Conception interne à rédiger par Joseph (format, mutex, neutralisation, politique d'échec). Le socle appelle `journaliser()` pour : `START`, `CONNECT`, `DISCONNECT cause=...`, `BUSY refuse`, `LINE_TOO_LONG (n/3)`, `TIMEOUT`, `PROTO ERR 400 BAD_CHAR`, erreurs système (`errno=<n>`), `SHUTDOWN`, `STOP`.

## 8. Gestion des erreurs (socle)

| Situation | Traitement |
|---|---|
| Argument invalide | `usage()` sur stderr, code 1, rien n'est créé (test R02) |
| `socket/setsockopt/bind/listen` | `perror()` puis sortie propre |
| `accept` : `EINTR`, `ECONNABORTED`, `EPROTO` | on recommence |
| `accept` : `EMFILE`, `ENFILE`, `ENOBUFS`, `ENOMEM` | journalisé, pause de 100 ms, on recommence |
| `malloc` / `pthread_create` échoue | socket fermée, place rendue, journalisé |
| `send` échoue (`EPIPE`, `ECONNRESET`, délai) | fin de session (`cause=envoi impossible`) ; pas de SIGPIPE (EX-09, R10) |
| `recv` : délai `SO_RCVTIMEO` | `ERR 408 TIMEOUT`, fin de session (EX-10, R11) |

## 9. Signaux

| Signal | Traitement |
|---|---|
| `SIGPIPE` | ignoré (`SIG_IGN`) **et** `MSG_NOSIGNAL` sur chaque `send()` |
| `SIGINT`, `SIGTERM` (bonus) | le gestionnaire écrit un `volatile sig_atomic_t` et appelle `shutdown()` sur la socket d'écoute (async-signal-safe) ; plus d'`accept`, attente de la fin des sessions (au plus 65 s) ; les threads clients bloquent ces signaux |

## 10. Limites de l'architecture

- **Mémoire virtuelle** : chaque thread réserve 8 Mio de pile (`ulimit -s`) ; au-delà de quelques centaines de clients, un pool de threads ou `epoll` est préférable (mesures à refaire sur la version complète, `make capacite`).
- **`SO_RCVTIMEO` est un délai par `recv()`** : un client qui envoie 1 octet toutes les 59 s n'est jamais déconnecté (Slowloris lent, ticket #27).
- **Pas de TLS ni d'authentification des sondes** : voir [SECURITY.md](SECURITY.md).
