# Matrice de conformité

> Statuts **réels** au 2026-12-07, établis par la recette complète exécutée dans un conteneur Ubuntu 24.04 (gcc 13.3.0, Valgrind 3.22.0, noyau WSL2 6.6.87.2) : `make test` → **32 tests, 32 PASS, 0 FAIL, 0 SKIP**.
> Légende : **Testé** = vérifié par un test automatisé qui passe ; **Implémenté** = présent et vérifiable par lecture de code, sans test dédié ; **Bonus** = hors barème obligatoire.
> Preuves : `tests/resultats.txt`, `tests/valgrind.txt`, `tests/tsan.txt`, `tests/extrait_soc.log`, `tests/capacite.txt`, `make unit`.

## Exigences EX-01 à EX-17

| Exigence | Description | Fichier | Responsable | Test | Statut | Preuve |
|---|---|---|---|---|---|---|
| EX-01 | `./serveur <port> [max_clients]`, défauts 7000/4, `strtol`, port 1024–65535 | `serveur.c` (`main`, `lire_entier`) | Marwan | C18 | Testé | 10 cas invalides → code 1, aucun journal créé |
| EX-02 | `SO_REUSEADDR`, `bind`, `listen(16)`, chaque appel testé, `perror` + sortie propre | `serveur.c` (`creer_socket_ecoute`) | Marwan | T1 (indirect) | Implémenté | lecture de code ; `BACKLOG 16` dans `commun.h` |
| EX-03 | Thread par client, contexte sur le tas libéré par le thread, `pthread_detach` | `serveur.c` | Marwan | T6, T10 | Testé | 5 threads pour 4 clients ; Valgrind 26 allocs / 26 frees |
| EX-04 | Test + incrément dans la même section critique, `BUSY`, fermeture, journal, décrément sous le même mutex | `etat.c` (`etat_reserver_place`), `serveur.c` (`refuser`) | Marwan | T6, C17 | Testé | 2 BUSY exactement ; `BUSY refuse` journalisé ; 4 places récupérées |
| EX-05 | Bannière `HELLO SOC-Collect v1` | `serveur.c` | Marwan | T1 | Testé | `HELLO SOC-Collect v1` |
| EX-06 | Lecture par ligne quel que soit le découpage, octets conservés | `net_util.c` (`lire_ligne`) | Marwan | T4, C10, C12, C11 | Testé | une seule réponse STATS ; commandes groupées et fragmentées OK |
| EX-07 | `ERR 413`, resynchronisation, fermeture au 3e dépassement + journal | `net_util.c`, `serveur.c` | Marwan | T5, C09, C13, C14 | Testé | 100 000 octets puis STATS OK ; `fermeture : 3 lignes trop longues` |
| EX-08 | Toute réponse via `envoyer_tout()` ; `repondre()` avec `vsnprintf` + contrôle de troncature | `net_util.c` | Marwan | tous | Testé | aucune réponse tronquée ; C16 (envoi interrompu géré) |
| EX-09 | Protection SIGPIPE (`SIG_IGN` + `MSG_NOSIGNAL`), justifiée dans le rapport | `serveur.c`, `net_util.c` | Marwan | T9, C16 | Testé | send() en EPIPE journalisé (errno=32), serveur vivant ; contre-expérience : sans protection le serveur meurt (`tests/sigpipe.txt`) |
| EX-10 | Inactivité > 60 s : `ERR 408 TIMEOUT` puis fermeture (`SO_RCVTIMEO`) | `serveur.c` (`poser_delais`) | Marwan | T8 | Testé | `ERR 408 TIMEOUT` après 60,4 s mesurées côté client ; `DISCONNECT cause=timeout` |
| EX-11 | Pas de `strtok`/`atoi` ; erreur explicite pour argument manquant, en trop, hors bornes | `protocole.c` | Samy | `make unit`, C01–C07 | Testé | 39 tests unitaires ; MISSING_ARG, TOO_MANY_ARGS, BAD_ARG, BAD_CHAR |
| EX-12 | Point de sortie unique (`goto fin`) : `close`, décrément, `DISCONNECT`, `free` | `serveur.c` (`gerer_client`) | Marwan | T9, T10, C17 | Testé | 1 seule socket ouverte au repos ; 0 octet perdu |
| EX-13 | État via `etat.c` sous mutex ; aucun appel bloquant en section critique | `etat.c`, `protocole.c` | Samy | T7, TSan | Testé | 400 id distincts, total +400 ; TSan 0 rapport |
| EX-14 | Ordre global des verrous en tête de `etat.h`, respecté ; mieux : un verrou à la fois | `etat.h` | Samy | TSan (lock-order) | Implémenté | commentaire en tête de `etat.h` ; aucune imbrication dans le code |
| EX-15 | Journal thread-safe (mutex dédié), fichier + stderr, `localtime_r`, neutralisation, aucun secret | `journal.c` | Joseph | C15, T7 | Testé | `\x0d`, `\x1b` dans `soc.log`, aucune fausse ligne |
| EX-16 | Client interactif, bannière, stdin → `envoyer_tout`, BUSY, fermeture serveur | `client.c` | Joseph | T6, C11, C19 | Testé | client reçoit BUSY → code 2 ; 8 cas d'arguments invalides → code 1 |
| EX-17 | `-frag <n>`, morceaux de n octets, 100 ms entre deux | `client.c` | Joseph | C11 | Testé | `-frag 1` : OK puis STATS |

## Tests T1 à T10 (sujet, 2.4)

| Test | Procédure | Attendu | Responsable | Statut | Résultat obtenu |
|---|---|---|---|---|---|
| T1 | `nc 127.0.0.1 7000` | `HELLO <service> v1` | Joseph | Testé | `HELLO SOC-Collect v1` |
| T2 | commande valide | `OK ...` | Samy | Testé | `OK 1` + ligne `ALERT id=1` dans le journal |
| T3 | `FOO` | `ERR 400 UNKNOWN_CMD`, session maintenue | Samy | Testé | `ERR 400 UNKNOWN_CMD` puis STATS répond |
| T4 | `STA` … 1 s … `TS\n` | une seule réponse STATS | Marwan | Testé | 1 réponse STATS, aucune erreur |
| T5 | 1 000 caractères | `ERR 413`, commande suivante OK | Marwan | Testé | `ERR 413 LINE_TOO_LONG` puis STATS |
| T6 | max_clients + 2 `nc` | exactement 2 BUSY, compteur revient à 0 | Marwan | Testé | 2 BUSY, 5 threads, `actifs=1` (la session STATS elle-même) |
| T7 | même opération simultanée | ids distincts (thème A) | Samy | Testé | 400 OK, 400 id distincts, total +400 |
| T8 | connexion muette | `ERR 408 TIMEOUT` après 60 s | Marwan | Testé | `ERR 408 TIMEOUT` après 60,4 s (mesure côté client) |
| T9 | Ctrl+C sur `nc` | pas de plantage, DISCONNECT journalisé | Joseph | Testé | `nc` tué par SIGINT, serveur vivant, DISCONNECT +1 |
| T10 | 20 connexions sous Valgrind | 0 octet perdu, aucun descripteur client ouvert | Joseph | Testé | 18 acceptées + 2 BUSY ; `All heap blocks were freed` ; `3 open (3 std)` ; 0 erreur |

## Tests complémentaires et bonus

| Test | Objet | Statut |
|---|---|---|
| C01–C08 | ligne vide, niveau, source, manquant, en trop, longueur source, octet nul, CRLF | Testé |
| C09 | limites exactes de MAX_LIGNE (256 / 257 octets, CRLF) | Testé |
| C10, C12 | commandes groupées, fragmentation en 4 morceaux | Testé |
| C11 | client `-frag 1` | Testé |
| C13, C14 | 100 000 octets ; 3 dépassements → fermeture | Testé |
| C15 | falsification du journal | Testé |
| C16 | déconnexion pendant un envoi (SIGPIPE) | Testé |
| C17 | places et descripteurs récupérés | Testé |
| C18, C19 | arguments serveur et client | Testé |
| B1 | `LAST <k>` | Bonus — Testé |
| B2 | limite par IP | Bonus — Testé |
| B3 | arrêt propre sur SIGINT | Bonus — Testé |
| TSan | recette sous `-fsanitize=thread` | Testé — 0 rapport (30 PASS, 2 SKIP : T8, T10) |
| ASan/UBSan | recette sous `-fsanitize=address,undefined` | Testé — 0 rapport (30 PASS, 2 SKIP) |

## Livrables (sujet, partie 6)

| Livrable | Emplacement | Statut |
|---|---|---|
| Sources, en-têtes, Makefile (`all`, `clean`, `tsan`) | racine | Fait |
| `tests/scenario.sh` et sa sortie complète | `tests/resultats.txt` | Fait |
| Extrait de journal ≥ 30 lignes (connexions, BUSY, erreurs, déconnexions) | `tests/extrait_soc.log` (147 lignes) | Fait |
| Sortie Valgrind de T10 | `tests/valgrind.txt` | Fait |
| RAPPORT.md (protocole, menaces + preuves, 3 questions, note d'une page, mesures, risques) | `RAPPORT.md` | Rédigé, **à relire et s'approprier par l'équipe** |
| Au moins un commit par jalon | historique Git | **Partiel** : le projet a été publié le 2026-12-08 en 12 commits thématiques sur `feature/soc-collect-integration`, à la date réelle de publication. Ils ne correspondent pas à des jalons J0–J5 réalisés à des dates distinctes ; les commits de relecture et de validation des membres suivront (tickets #22 à #26). |

## Correspondance avec la grille d'évaluation

| Critère | Points | Éléments |
|---|---|---|
| A1 Compilation, socket, retours système | 1 | 0 avertissement ; EX-02 |
| A2 Thread par client | 1,5 | EX-03, T10 |
| A3 MAX_CLIENTS | 1,5 | EX-04, T6 |
| A4 Flux TCP | 1,5 | EX-06, EX-08, T4, C10–C12 |
| A5 Client + `-frag` | 0,5 | EX-16, EX-17, C11 |
| B1 Lignes longues, entrées malformées | 1,5 | EX-07, EX-11, T5, C01–C14 |
| B2 Valgrind | 1 | T10 |
| B3 Conditions de course | 1 | T7, TSan |
| B4 Inactivité + SIGPIPE | 0,5 | T8, T9, C16 |
| B5 Journal | 1 | EX-15, C15 |
| C1–C4 Qualité du code | 4 | modules, `etat.h`, `goto fin`, `scenario.sh` |
| D1–D5 Synthèse SI | 5 | `RAPPORT.md` |
