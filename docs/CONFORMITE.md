# Matrice de conformité

> Statuts **réels** de la version actuelle, établis le 2026-12-11 dans un conteneur Ubuntu 24.04 (gcc 13.3.0, Valgrind 3.22.0), avec `journal.c` et `client.c` réels et le protocole encore en stub : `make test-socle` → **14 tests, 14 PASS, 0 FAIL, 0 SKIP** (`tests/socle_resultats.txt`) ; `make test` → **19 tests, 14 PASS, 0 FAIL, 5 SKIP** (`tests/resultats.txt`) ; `make test-journal` → **10 PASS, 0 FAIL** (aussi sous Valgrind, TSan, ASan/UBSan).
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
| EX-11 | pas de `strtok`/`atoi` ; erreurs explicites des arguments | `protocole.c` | Samy | P02, P03, P07, P09, M1 | Testé (`strcspn` + `strtol` contrôlé ; 37 entrées invalides unitaires + 6 réseau ; compteurs inchangés) |
| EX-12 | point de sortie unique : `close`, décrément, `DISCONNECT`, `free` | `serveur.c` | Marwan | R09, R12, R14 | Testé |
| EX-13 | état via `etat.c` sous mutex, aucun appel bloquant en section critique | `etat.c` | Samy | P12, P13, T7 | Testé (8 000 ids distincts et consécutifs ; instantanés cohérents ; TSan 0 rapport ; sans le verrou, TSan détecte la course) |
| EX-14 | ordre global des verrous en tête de `etat.h` | `etat.h` | Samy | lecture, P12, P13 | Fait (`verrou_clients` → `verrou_etat` → `g_mutex` ; jamais deux verrous tenus) |
| EX-15 | journal thread-safe, fichier + stderr, `localtime_r`, neutralisation | `journal.c` | Joseph | J01–J10, S1, S2, S4 | Testé (mutex dédié ; 8 threads × 2 000 lignes intactes ; neutralisation `\xNN` ; `/dev/full` ; TSan, ASan/UBSan, Valgrind : 0 rapport) |
| EX-16 | client interactif | `client.c` | Joseph | C1, C3, C4 | Testé (bannière, 1 réponse par ligne, `BUSY` → code 3, fermeture par le serveur) |
| EX-17 | client `-frag <n>` | `client.c` | Joseph | C2 | Testé (15 octets en 5 morceaux, ≥ 0,4 s, 1 réponse) |

## Tests T1 à T10 (sujet, 2.4)

Recette officielle : `tests/scenario.sh` (`make test` → `tests/resultats.txt`), exécutée le 2026-12-11 dans un conteneur Ubuntu 24.04 (gcc 13.3.0, Valgrind 3.22.0) sur la **version complète** (`protocole=reel etat=reel journal=reel client=reel`, sans stubs) : **19 tests, 19 PASS, 0 FAIL, 0 SKIP**.

| Test | Objet | Couvert par le socle ? | Statut recette |
|---|---|---|---|
| T1 | bannière | oui (R01) | Testé |
| T2 | commande valide `OK ...` | non (métier) | Testé (`OK <id>` puis `STATS` au format exact) |
| T3 | `FOO` → `ERR 400 UNKNOWN_CMD` | non (métier) | Testé (session maintenue, `STATS` répond ensuite) |
| T4 | fragmentation `STA` … `TS` | partiellement (R04, sans STATS) | Testé (une seule réponse `STATS`) |
| T5 | 1 000 caractères | oui (R05) | Testé (`ERR 413` puis `STATS` traité normalement) |
| T6 | max_clients + 2 `nc` | oui pour BUSY et threads (R07) | Testé (2 BUSY sur 2 ; 4 nouvelles sessions acceptées ensuite ; `STATS actifs=1` après fermeture) |
| T7 | opérations simultanées, ids distincts | non (métier) | Testé (4 sondes × 25 `ALERT` simultanées : 100 ids distincts, `STATS total=100`) |
| T8 | connexion muette | oui (R11) | Testé (`ERR 408 TIMEOUT` après 60 s, `cause=timeout` dans `soc.log`) |
| T9 | Ctrl+C sur `nc` | oui (R09) | Testé (`DISCONNECT` dans `soc.log`, serveur vivant) |
| T10 | 20 connexions sous Valgrind | partiellement (R14) | Testé (18 sessions + 2 BUSY ; 26 allocs / 26 frees ; 0 descripteur client ; 0 erreur → `tests/valgrind.txt`) |

Tests complémentaires de la recette : S1 (format et permissions de `soc.log`, fichier identique à stderr), S2 (falsification par le réseau), S3 (octet nul), S4 (aucun rapport de sanitizer), M1 (6 entrées malformées → `ERR 400`, session maintenue), C1–C4 (client). Sous `serveur_tsan` et `serveur_asan` (`--rapide --sans-valgrind`) : 17 PASS, 0 FAIL, 2 SKIP (T8 et T10, exclus par `--rapide` / `--sans-valgrind`), 0 rapport de sanitizer.

Tests unitaires du protocole et de l'état (`make unit`, `unit-tsan`, `unit-asan`) : **14 tests (P00–P13), 14 PASS, 0 FAIL** dans chacune des quatre exécutions (normale, Valgrind sans fuite ni descripteur ouvert, TSan, ASan/UBSan).

Tests unitaires du journal (`make test-journal`, `test-journal-tsan`, `test-journal-asan`) : **10 tests, 10 PASS, 0 FAIL** dans chacune des quatre exécutions (normale, Valgrind, TSan, ASan/UBSan).

## Bonus

| Bonus | Responsable | Statut |
|---|---|---|
| Arrêt propre SIGINT | Marwan | Testé (R13) |
| Limite par IP | Marwan | Testé (R08) |
| `LAST <k>` | Samy | Testé (P00, P07, P08, P13 : ordre, contenu, 11 `k` invalides, octets de contrôle neutralisés, lecture concurrente) |

## Livrables (sujet, partie 6)

| Livrable | Emplacement | Statut |
|---|---|---|
| Sources, en-têtes, Makefile (`all`, `clean`, `tsan`) | racine | Fait (tous les modules réels, stubs retirés) |
| `tests/scenario.sh` et `tests/resultats.txt` | `tests/` | Fait (version stub du protocole ; à relancer sur la version complète) |
| Extrait de journal ≥ 30 lignes | `tests/extrait_soc.log` | Fait (55 lignes : START, CONNECT, BUSY, LINE_TOO_LONG, TIMEOUT, BAD_CHAR, DISCONNECT, SHUTDOWN, STOP) ; sans alertes métier tant que le protocole est absent |
| Sortie Valgrind de T10 | `tests/valgrind.txt` | Fait (à relancer sur la version complète) |
| RAPPORT.md | racine | En préparation |
| Au moins un commit par jalon | historique Git | Historique honnête : PR #30 (version complète générée, publiée le 2026-12-08), puis cette restructuration ; les commits des jalons suivants seront ceux de chaque membre |
