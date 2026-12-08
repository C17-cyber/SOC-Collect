# SOC-Collect v1.0.0 — ESGI B3

> **Brouillon** : à publier par Marwan **après** fusion de la PR d'intégration dans `main` et validation de l'équipe (ticket #21). Les chiffres ci-dessous proviennent de `tests/` et de la CI GitHub Actions ; à mettre à jour si le code change avant la remise.

## Fonctionnalités

- Serveur TCP/IPv4 multithread : `./serveur [port] [max_clients] [max_par_ip]` (défauts 7000 / 4 / illimité).
- Protocole texte SOC : `ALERT <INFO|WARN|CRIT> <source> <message>` → `OK <id>`, `STATS`, `QUIT`, erreurs explicites `ERR 400 / 408 / 413`.
- Identifiant d'alerte global unique, compteurs par niveau, journal `soc.log` horodaté avec IP:port.
- Client C interactif `./client <ip> <port> [-frag <n>]` (mode fragmenté pour prouver la reconstitution des lignes).
- **Bonus** : `LAST <k>` (10 dernières alertes), arrêt propre sur SIGINT/SIGTERM, limite de connexions par IP.

## Architecture

Un thread POSIX détaché par client, contexte alloué sur le tas, point de sortie unique par session. État partagé isolé dans `etat.c` derrière deux mutex, journal derrière un troisième ; un seul verrou tenu à la fois, ordre global documenté dans `etat.h`. Détails : `docs/ARCHITECTURE.md`.

## Sécurité

Lecture bornée et resynchronisation des lignes trop longues, analyse stricte sans `strtok`/`atoi`, `MAX_CLIENTS` + `BUSY` sans création de thread, délai d'inactivité de 60 s, `SIGPIPE` ignoré + `MSG_NOSIGNAL`, neutralisation des octets de contrôle dans le journal. Détails : `docs/SECURITY.md`, `RAPPORT.md` §4.

## Tests

| Environnement | Recette (T1–T10 + C01–C19 + B1–B3) | Valgrind (T10) | ThreadSanitizer | ASan + UBSan |
|---|---|---|---|---|
| Local, Ubuntu 24.04 / gcc 13.3.0 | 32/32 PASS | 0 fuite, 0 erreur, 3 descripteurs std | 0 rapport | 0 rapport |
| GitHub Actions, ubuntu-24.04 | 32/32 PASS | 0 fuite, 0 erreur, 0 descripteur ouvert par le serveur | 0 rapport | 0 rapport |

Sous TSan et ASan, T8 (60 s) et T10 (Valgrind) sont volontairement non exécutés (SKIP), car non pertinents sous instrumentation.

## Mesures (locales)

| Clients | Threads | RSS | VSZ | Réponse STATS |
|:-:|:-:|:-:|:-:|:-:|
| 4 | 5 | 1,5 Mio | 34,7 Mio | 0,167 ms |
| 50 | 51 | 1,8 Mio | 402,8 Mio | 0,166 ms |
| 200 | 201 | 5,0 Mio | 1 603,4 Mio | 0,184 ms |

## Documentation

`README.md`, `RAPPORT.md`, `docs/ARCHITECTURE.md`, `docs/PROTOCOL.md`, `docs/SECURITY.md`, `docs/CONFORMITE.md`, `docs/RESPONSABILITES.md`, `docs/CONTRIBUTING.md`, `docs/ROADMAP.md`.

## Limitations

- Ni chiffrement ni authentification des sondes (TLS mutuel recommandé).
- `SO_RCVTIMEO` est un délai par `recv()` : un client très lent peut garder sa place (#27).
- Limite par IP désactivée par défaut.
- Modèle un thread par client : coûteux au-delà de quelques centaines de sondes.
- Journal local sans intégrité cryptographique ; état en mémoire perdu au redémarrage.
