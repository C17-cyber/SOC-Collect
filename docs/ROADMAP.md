# Feuille de route

> Jalons et checkpoints du sujet (partie 4). État réel au 2026-12-08, après la restructuration collaborative : seul le socle réseau est présent dans la version courante.

| Jalon | Contenu | Checkpoint vérifiable | Responsable(s) | État |
|---|---|---|---|---|
| **J0 — Lancement** | thème A, rôles, dépôt, arborescence, Makefile, en-têtes avec le contrat d'interface | C0 : `make` compile sans avertissement | Marwan | ✅ |
| **J1 — Socle réseau** | EX-01, EX-02, EX-05, EX-06, EX-08 ; QUIT ; client EX-16 | C1 : `nc` reçoit HELLO, QUIT → BYE, T4 réussi | Marwan (serveur ✅), Samy (QUIT 🛠️), Joseph (client 🛠️) | 🟡 |
| **J2 — Concurrence** | EX-03, EX-04, EX-12 ✅ ; journal EX-15, état partagé | C2 : `max_clients = 4`, le 5e `nc` reçoit BUSY, journal cohérent | Marwan ✅, Joseph 🛠️, Samy 🛠️ | 🟡 |
| **J3 — Protocole métier** | ALERT, STATS, erreurs, EX-11, EX-13, EX-14 ; intégration dans `gerer_client` | C3 : scénario nominal + T7 | Samy 🛠️ (intégration : contrat déjà branché) | ⏳ |
| **J4 — Durcissement & recette** | EX-07, EX-09, EX-10 ✅ ; neutralisation, `scenario.sh`, Valgrind, `make tsan`, relecture croisée | C4 : T1 à T10 ; Valgrind 0 octet perdu | Joseph 🛠️ (+ tous) | 🟡 |
| **J5 — Synthèse SI** | mesures de capacité, registre des risques, note DSI, questions | C5 : RAPPORT.md complet | Marwan, Joseph, Samy | ✍️ |
| **Remise** | dernier commit, archive, démonstration de 2 tests tirés au sort | dépôt figé | Marwan | ⏳ |

## Bonus (+1 maximum)

| Bonus | Responsable | État |
|---|---|---|
| Arrêt propre sur SIGINT | Marwan | ✅ testé (R13) |
| Limite de connexions par IP | Marwan | ✅ testé (R08), désactivée par défaut |
| `LAST <k>` | Samy | 🛠️ |

## Après le workshop (pistes, hors barème)

1. Échéance absolue par ligne (`poll`) contre le Slowloris lent (#27).
2. TLS mutuel.
3. Pool de threads + file bornée, puis comparaison avec `epoll`.
4. Export du journal vers syslog / SIEM.
5. Persistance des compteurs.
