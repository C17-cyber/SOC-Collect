# Matrice de conformité

> Statuts **réels** de la version actuelle (socle collaboratif), établis le 2026-12-08 dans un conteneur Ubuntu 24.04 (gcc 13.3.0, Valgrind 3.22.0) : `make test-socle` → **14 tests, 14 PASS, 0 FAIL, 0 SKIP** (`tests/socle_resultats.txt`).
> Légende : **Testé** = vérifié par un test automatisé qui passe sur cette version ; **Implémenté** = présent, vérifiable par lecture de code, sans test dédié ; **À faire** = module non encore écrit ; **Non applicable** = dépend d'un module absent.
> Les résultats de la première version complète (PR #30 : 32/32, 39 tests unitaires) **ne s'appliquent pas** à cette version.

## Exigences EX-01 à EX-17

| Exigence | Description | Fichier | Responsable | Test | Statut |
|---|---|---|---|---|---|
| EX-01 | `./serveur <port> [max_clients]`, `strtol`, port 1024–65535 | `serveur.c` | Marwan | R02 | Testé (8 cas invalides → code 1) |
| EX-02 | `SO_REUSEADDR`, `bind`, `listen(16)`, retours testés | `serveur.c` | Marwan | R01 (indirect) | Implémenté |
| EX-03 | thread par client, contexte sur le tas, `pthread_detach` | `serveur.c` | Marwan | R07, R14 | Testé (5 threads pour 4 sessions ; Valgrind 16 allocs / 16 frees) |
| EX-04 | test + incrément dans la même section critique, `BUSY`, journal | `serveur.c` | Marwan | R07, R08 | Testé (2 BUSY sur 2) |
| EX-05 | bannière `HELLO SOC-Collect v1` | `serveur.c` | Marwan | R01 | Testé |
| EX-06 | lecture par ligne quel que soit le découpage | `net_util.c` | Marwan | R04 | Testé (coupée en 2, groupées par 3, 4 morceaux) |
| EX-07 | `ERR 413`, resynchronisation, fermeture au 3e | `net_util.c`, `serveur.c` | Marwan | R05, R06 | Testé (1 000 et 100 000 octets) |
| EX-08 | toute réponse via `envoyer_tout()` ; `repondre()` borné | `net_util.c` | Marwan | R03, R10 | Testé |
| EX-09 | protection SIGPIPE (`SIG_IGN` + `MSG_NOSIGNAL`), justifiée | `serveur.c`, `net_util.c` | Marwan | R10, `make sigpipe` | Testé (EPIPE journalisé ; sans protection le serveur meurt) |
| EX-10 | inactivité > 60 s : `ERR 408 TIMEOUT` puis fermeture | `serveur.c` | Marwan | R11 | Testé (60,1 s) |
| EX-11 | pas de `strtok`/`atoi` ; erreurs explicites des arguments | `protocole.c` | Samy | — | À faire |
| EX-12 | point de sortie unique : `close`, décrément, `DISCONNECT`, `free` | `serveur.c` | Marwan | R09, R12, R14 | Testé |
| EX-13 | état via `etat.c` sous mutex, aucun appel bloquant en section critique | `etat.c` | Samy | — | À faire |
| EX-14 | ordre global des verrous en tête de `etat.h` | `etat.h` | Samy | — | À faire (squelette présent) |
| EX-15 | journal thread-safe, fichier + stderr, `localtime_r`, neutralisation | `journal.c` | Joseph | — | À faire (stub temporaire) |
| EX-16 | client interactif | `client.c` | Joseph | — | À faire |
| EX-17 | client `-frag <n>` | `client.c` | Joseph | — | À faire |

## Tests T1 à T10 (sujet, 2.4)

La recette officielle (`tests/scenario.sh`) est **à écrire par Joseph**. Correspondance indicative avec les tests du socle, qui ne la remplacent pas :

| Test | Objet | Couvert par le socle ? | Statut recette |
|---|---|---|---|
| T1 | bannière | oui (R01) | À faire |
| T2 | commande valide `OK ...` | non (métier) | Non applicable |
| T3 | `FOO` → `ERR 400 UNKNOWN_CMD` | non (métier) | Non applicable |
| T4 | fragmentation `STA` … `TS` | partiellement (R04, sans STATS) | À faire |
| T5 | 1 000 caractères | oui (R05) | À faire |
| T6 | max_clients + 2 `nc` | oui pour BUSY et threads (R07) ; le compteur `STATS` est métier | À faire |
| T7 | opérations simultanées, ids distincts | non (métier) | Non applicable |
| T8 | connexion muette | oui (R11) | À faire |
| T9 | Ctrl+C sur `nc` | oui (R09) | À faire |
| T10 | 20 connexions sous Valgrind | partiellement (R14 : 14 connexions, sans journal réel) | À faire |

## Bonus

| Bonus | Responsable | Statut |
|---|---|---|
| Arrêt propre SIGINT | Marwan | Testé (R13) |
| Limite par IP | Marwan | Testé (R08) |
| `LAST <k>` | Samy | À faire |

## Livrables (sujet, partie 6)

| Livrable | Emplacement | Statut |
|---|---|---|
| Sources, en-têtes, Makefile (`all`, `clean`, `tsan`) | racine | Socle fait ; modules de Samy et Joseph à faire |
| `tests/scenario.sh` et `tests/resultats.txt` | `tests/` | À faire (Joseph) |
| Extrait de journal ≥ 30 lignes | `tests/` | À faire (nécessite `journal.c`) |
| Sortie Valgrind de T10 | `tests/valgrind.txt` | À faire (Joseph) |
| RAPPORT.md | racine | En préparation |
| Au moins un commit par jalon | historique Git | Historique honnête : PR #30 (version complète générée, publiée le 2026-12-08), puis cette restructuration ; les commits des jalons suivants seront ceux de chaque membre |
