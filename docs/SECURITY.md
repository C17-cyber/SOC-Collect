# Sécurité de SOC-Collect

> Responsable : **Joseph**. Ce serveur est un **projet pédagogique**. Il n'est pas prêt pour la production : pas de chiffrement, pas d'authentification des sondes, pas d'intégrité cryptographique des alertes.

## 1. Modèle de menace

| Actif | Pourquoi il compte |
|---|---|
| Disponibilité du collecteur | Sans lui, les alertes des sondes sont perdues |
| Intégrité des compteurs et des id | Les analystes décident sur ces chiffres |
| Intégrité du journal `soc.log` | Base de l'investigation après incident |
| Processus serveur | Un plantage coupe toutes les sondes |

**Attaquant considéré** : tout hôte capable d'ouvrir une connexion TCP vers le port du service (réseau interne). Il peut envoyer n'importe quels octets, ouvrir beaucoup de connexions, ne rien envoyer, se déconnecter brutalement.

**Hors périmètre** (documenté, non traité) : écoute du réseau, usurpation de sonde, attaquant local sur la machine du serveur, déni de service volumétrique au niveau réseau.

## 2. Mécanismes implémentés

| Menace (sujet 3.1) | Contre-mesure | Exigence | Preuve |
|---|---|---|---|
| Débordement de tampon | `recv()` jamais plus grand que la place libre de `tampon_ligne_t` ; copie bornée ; `ERR 413` ; resynchronisation au `\n` suivant | EX-06, EX-07 | T5, C09, C13 (100 000 octets), Valgrind 0 erreur, ASan 0 rapport |
| Entrée malformée | Analyse stricte sans `strtok`/`atoi` ; `strtol` contrôlé (`errno`, `endptr`, bornes) ; octet nul rejeté | EX-11 | C01 à C08, `make unit` |
| Saturation | `MAX_CLIENTS` + `BUSY`, aucun thread créé au-delà ; bonus : limite par IP | EX-04 | T6 (5 threads pour 4 clients + 2 refus), B2 |
| Connexion muette | `SO_RCVTIMEO` 60 s → `ERR 408 TIMEOUT` ; `SO_SNDTIMEO` 10 s contre un client qui ne lit plus | EX-10 | T8 (60,4 s) |
| Condition de course | Test + incrément dans la même section critique ; id attribué sous le verrou des compteurs | EX-04, EX-13 | T7 (400 id distincts), TSan 0 rapport |
| Interblocage | Un seul verrou tenu à la fois ; ordre global documenté dans `etat.h` | EX-14 | relecture + TSan (`lock-order-inversion` non signalé) |
| Arrêt brutal (SIGPIPE) | `SIGPIPE` ignoré + `MSG_NOSIGNAL` | EX-09 | T9, C16 (EPIPE provoqué), contre-expérience `make sigpipe` |
| Fuite de descripteurs / mémoire | Point de sortie unique `fin:` | EX-12 | T10 Valgrind, C17 (`/proc/<pid>/fd`) |
| Falsification du journal | Octets < 0x20, 0x7F, ≥ 0x80 et `\` réécrits en `\xNN` avant écriture | EX-15 | C15 : `\r` + fausse ligne + ESC neutralisés |

### Fonctions évitées

| Évitée | Raison | Utilisée à la place |
|---|---|---|
| `atoi` | aucune détection d'erreur | `strtol` + `errno` + `endptr` + bornes |
| `strtok` | état global, non réentrante | `mot_suivant()` (découpage local) |
| `localtime` | tampon statique partagé | `localtime_r` |
| `sprintf`, `strcat` | non bornées | `snprintf`/`vsnprintf` + contrôle de troncature |
| `gets` | non bornée | `recv` borné, `read` borné (client) |
| `strerror` dans le journal | non garantie réentrante | numéro `errno` |

## 3. Politique de journalisation

- Écrit dans `soc.log` **et** sur stderr, sous `verrou_journal`.
- Événements : `START`, `CONNECT`, `DISCONNECT cause=...`, `BUSY refuse`, `ALERT id=...`, `PROTO ERR ...`, `LINE_TOO_LONG (n/3)`, `TIMEOUT`, `SHUTDOWN`, `STOP`, erreurs système.
- **Aucun secret** : le protocole n'en transporte pas. Le contenu des lignes erronées est journalisé (neutralisé) car il est utile à l'investigation ; ne jamais y faire transiter de mot de passe.
- **Échec d'écriture** : la ligne est toujours copiée sur stderr, l'échec est compté et signalé une fois. Le service continue (on privilégie la disponibilité de la collecte) **[décision équipe]**. En production, rediriger stderr vers journald et superviser ce compteur.

## 4. Risques résiduels

| Risque | Impact | Correction possible |
|---|---|---|
| Pas de TLS | alertes lisibles et modifiables sur le réseau | TLS 1.3 (OpenSSL), idéalement mutuel |
| Pas d'authentification des sondes | fausses alertes, pollution des statistiques | certificat client (mTLS) ou jeton par sonde |
| Pas d'intégrité du journal | un administrateur local peut le modifier | export syslog/SIEM, chaînage de hachés, stockage WORM |
| Slowloris lent | 1 octet toutes les 59 s garde une place indéfiniment | échéance absolue par ligne (`poll` + temps restant) |
| Limite par IP désactivée par défaut | un seul hôte peut occuper toutes les places | activer `max_par_ip` (3e argument) ; derrière un NAT, prévoir une liste blanche |
| Un thread par client | 8 Mio de VSZ par session ; limite système de threads | pool de threads + file bornée, ou `epoll` |
| État en mémoire | compteurs perdus au redémarrage | persistance (fichier ou base) |
| Écoute sur toutes les interfaces | service exposé plus que nécessaire | lier à l'interface d'administration, pare-feu |

## 5. Procédure de vérification

```bash
make                 # zéro avertissement (-Wall -Wextra -Werror)
make unit            # protocole hors réseau
make test            # recette T1..T10 + compléments -> tests/resultats.txt
make valgrind        # T10 seul -> tests/valgrind.txt
make test-tsan       # recette sous ThreadSanitizer -> tests/tsan.txt
make asan && SERVEUR=$PWD/serveur_asan bash tests/scenario.sh --rapide --sans-valgrind
```

> [!NOTE]
> ThreadSanitizer ne voit que les entrelacements réellement exécutés : zéro rapport est un indice fort, pas une preuve. La preuve d'absence d'interblocage repose sur la règle « un verrou à la fois », vérifiable par relecture de `etat.c` et `journal.c`.

> [!WARNING]
> Sur les noyaux récents (`vm.mmap_rnd_bits=32`), le TSan de GCC 13 échoue avec `unexpected memory mapping`. `tests/tsan.sh` lance alors le serveur avec `setarch -R` (ASLR désactivée pour ce seul processus) ; en Docker il faut `--security-opt seccomp=unconfined` ; en CI on règle `vm.mmap_rnd_bits=28`.

Les tests de saturation ne doivent être lancés **que sur 127.0.0.1**, contre un serveur lancé par le script lui-même.
