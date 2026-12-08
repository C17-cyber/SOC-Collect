# Feuille de route

> Jalons et checkpoints du sujet (partie 4). État au 2026-12-07 : travail **local** prêt ; publication sur GitHub à faire par chaque membre (voir [GITHUB_SETUP.md](GITHUB_SETUP.md)).

| Jalon | Contenu | Checkpoint vérifiable | Responsable(s) | État local |
|---|---|---|---|---|
| **J0 — Lancement** | Thème A, rôles, dépôt, arborescence, Makefile, en-têtes avec le contrat d'interface | C0 : `make` compile sans avertissement | Marwan | ✅ fait localement |
| **J1 — Socle réseau** | EX-01, EX-02, EX-05, EX-06, EX-08, QUIT, client EX-16 | C1 : `nc` reçoit HELLO, QUIT → BYE, T4 réussi | Marwan (serveur), Joseph (client) | ✅ T1, T4 PASS |
| **J2 — Concurrence** | EX-03, EX-04, EX-12, EX-15 | C2 : `max_clients = 4`, le 5e `nc` reçoit BUSY, journal cohérent | Marwan, Joseph (journal), Samy (état) | ✅ T6 PASS |
| **J3 — Protocole métier** | ALERT, STATS, codes d'erreur, EX-11, EX-13, EX-14 | C3 : scénario nominal + T7 devant l'enseignant | Samy | ✅ T2, T3, T7 PASS |
| **J4 — Durcissement & recette** | EX-07, EX-09, EX-10, neutralisation, `scenario.sh`, Valgrind, `make tsan`, relecture croisée | C4 : T1 à T10 passés ; Valgrind 0 octet perdu, aucun descripteur en trop | Joseph (+ tous) | ✅ 32/32 PASS |
| **J5 — Synthèse SI** | Mesures de capacité, registre des risques, note DSI, questions | C5 : RAPPORT.md complet | Marwan (mesures, architecture), Joseph (risques), Samy (protocole) | ✅ rédigé, à relire |
| **Remise** | Dernier commit, archive, démonstration de 2 tests tirés au sort | dépôt figé | Marwan | ⏳ à faire |

## Bonus (+1 maximum)

| Bonus | État | Test |
|---|---|---|
| `LAST <k>` avec tampon circulaire | ✅ implémenté | `make unit`, B1 |
| Arrêt propre sur SIGINT | ✅ implémenté | B3, T10 |
| Limite de connexions par IP | ✅ implémenté (désactivé par défaut) | B2 |

## Après le workshop (pistes, hors barème)

1. Échéance absolue par ligne (`poll`) contre le Slowloris lent.
2. TLS mutuel avec OpenSSL.
3. Pool de threads + file bornée, puis comparaison avec `epoll`.
4. Export du journal vers syslog / SIEM.
5. Persistance des compteurs.
