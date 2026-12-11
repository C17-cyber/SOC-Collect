# Fiches de mission

> Le sujet prévoit un **binôme** (développeur A « Réseau & concurrence », développeur B « Protocole & recette », partie 5). L'équipe compte **trois** membres : la partie B est répartie entre Samy (protocole, état) et Joseph (journal, client, recette). **Cette organisation doit être validée par l'enseignant.**
>
> Ces fiches donnent les **exigences, signatures, critères d'acceptation et tests** : elles ne contiennent pas les implémentations. Chacun **écrit, teste et publie lui-même** son module, depuis son compte et sa branche. L'enseignant interroge individuellement : chacun doit pouvoir expliquer chaque ligne qu'il a poussée.
>
> Règles communes : [CONTRIBUTING.md](CONTRIBUTING.md) · Intégration et stubs : [INTEGRATION.md](INTEGRATION.md) · Protocole : [PROTOCOL.md](PROTOCOL.md).

---

## Marwan — Team Leader, Lead Developer & Network Architect

**Branche** : `feature/marwan-network` · **État** : socle réseau disponible ✅

### Fichiers attribués
`commun.h`, `serveur.c`, `net_util.c`, `net_util.h`, `Makefile`, `stubs/`, `tests/socle_reseau.sh`, `tests/client_epipe.pl`, `tests/capacite.sh`, `tests/contre_experience_sigpipe.sh`, `.github/workflows/ci.yml`, `docker/Dockerfile`, `README.md`, `docs/ARCHITECTURE.md`, `docs/INTEGRATION.md`.

### Exigences du sujet
EX-01 à EX-10, EX-12 ; bonus arrêt propre SIGINT et limite par IP ; J5 : mesures de capacité, partie architecture du rapport.

### Reste à faire
1. Relire et maîtriser ligne par ligne `serveur.c` et `net_util.c` (code produit avec un assistant IA : voir la déclaration du rapport).
2. Relire les PR de Samy et Joseph (grille sécurité 3.1), fusionner après approbation.
3. Intégration finale : `make complet`, retrait des stubs ([INTEGRATION.md](INTEGRATION.md)).
4. `make capacite` sur la version complète ; §2, §6 et §8 du rapport.
5. Administration GitHub : protection de `main`, checks obligatoires, release.

### Critères d'acceptation
- `make` : zéro avertissement ; `make test-socle` : 14/14 PASS ; CI verte.
- Démonstration en direct : le 5e `nc` reçoit `BUSY` ; `ps -o nlwp= -p <pid>`.

### Questions possibles de l'enseignant
1. Pourquoi ne pas passer `&fd` à `pthread_create` ?
2. Que se passe-t-il si `pthread_create` échoue ? Qui libère quoi ?
3. Pourquoi `pthread_detach` ? Que se passerait-il sans ?
4. Montrez où se trouvent le test et l'incrément de `nb_clients`. Pourquoi dans la même section critique ?
5. `lire_ligne` reçoit `"PI"`, `"NG\nTI"`, `"ME\n"` : déroulez l'algorithme.
6. Que fait le serveur avec une ligne de 100 000 octets ? Quelle mémoire utilise-t-il ?
7. Pourquoi `MSG_NOSIGNAL` **et** `SIG_IGN` ? Comment avez-vous provoqué un vrai EPIPE ?
8. Un client envoie un octet toutes les 59 s : que se passe-t-il ?
9. Pourquoi le gestionnaire de SIGINT appelle-t-il `shutdown()` et pas `close()` ou `printf()` ?
10. Pourquoi la VSZ croît-elle de 8 Mio par client alors que la RSS reste faible ?

### Messages de commit suggérés (pour de futurs changements réels)
- `perf(capacite): measure 4/50/200 clients on the complete server`
- `fix(net): <correction précise> (EX-xx)`
- `chore(integration): remove temporary stubs after full integration`
- `docs(rapport): write capacity analysis and CIO note`

---

## Samy — Backend Developer & SOC Protocol Engineer

**Branche** : `feature/samy-protocol` · **État** : 🔍 implémenté et testé, en revue (PR vers `main`)

> Aucune contribution de code de Samy n'avait été poussée. À la demande de Marwan, `etat.h`, `etat.c`, `protocole.c`, `tests/test_protocole.c` et la documentation associée ont été écrits avec un assistant IA (Claude Code) et publiés depuis le compte de Marwan. Ce n'est **pas** présenté comme le travail personnel de Samy : il doit relire la PR (revue demandée), pouvoir expliquer chaque choix, et l'enseignant doit en être informé (voir la déclaration de `RAPPORT.md`).

### Fichiers attribués
À créer : `protocole.c`, `etat.c`, `tests/test_protocole.c`. À compléter : `etat.h` (squelette), `docs/PROTOCOL.md` (sections 3 et 4.2), `RAPPORT.md` §2.2 et §3.
Ne pas modifier sans accord de l'équipe : `protocole.h`, `commun.h`, `journal.h`.

### Exigences du sujet
Thème A (ALERT, STATS, QUIT), conventions communes, EX-11, EX-13, EX-14 ; bonus `LAST <k>`. Partie 5 : « commandes métier testées hors réseau » (J3).

### Signatures disponibles
```c
/* protocole.h — imposée par le sujet, à implémenter dans protocole.c */
action_t traiter_commande(const contexte_client_t *ctx, const char *ligne,
                          char *reponse, size_t taille);

/* commun.h — fournie par serveur.c : sessions actives (pour STATS) */
unsigned serveur_clients_actifs(void);

/* journal.h — fournie par Joseph (stub en attendant) */
void journaliser(const char *niveau, const contexte_client_t *ctx, const char *fmt, ...);
```
Les fonctions de `etat.h` sont **à concevoir par Samy** (enregistrement d'une alerte avec identifiant, lecture des compteurs, dernières alertes pour le bonus).

### Ordre de développement conseillé
1. `etat.h` : ordre global des verrous (EX-14) et signatures des fonctions d'accès.
2. `etat.c` : données `static`, mutex, fonctions d'accès (EX-13).
3. `protocole.c` : découpage de la ligne, `QUIT`, commande inconnue.
4. `ALERT` puis `STATS`, avec toutes les erreurs explicites (EX-11).
5. `tests/test_protocole.c` + `make unit` (le programme de test définit lui-même `serveur_clients_actifs()`).
6. Bonus `LAST <k>`.
7. `docs/PROTOCOL.md`, rapport §2.2 et §3.

### Critères d'acceptation
- `make` : zéro avertissement avec `protocole.c` + `etat.c` (le stub est remplacé automatiquement) ; `make test-socle` reste à 14/14.
- `make unit` : 0 échec, avec au moins 5 entrées malformées (argument manquant, en trop, non numérique, négatif, niveau invalide).
- Une alerte invalide ne modifie aucun compteur.
- T7 (recette de Joseph) : identifiants tous distincts sous accès simultanés ; TSan : 0 rapport.
- Aucune variable partagée hors de `etat.c` ; aucun appel bloquant sous un verrou ; ordre des verrous documenté et respecté.

### Tests à réaliser
`make unit`, puis avec Joseph : T2, T3, T4, T6 (compteur), T7 ; `make tsan` + recette.

### Livrables
`protocole.c`, `etat.c`, `etat.h`, `tests/test_protocole.c`, `docs/PROTOCOL.md`, rapport §2.2, §3, question 3.

### Questions possibles de l'enseignant
1. Pourquoi `strtok` pose-t-il problème dans un serveur multithread ?
2. Que retourne `strtol("12abc", ...)` ? Comment détectez-vous l'erreur ?
3. Comment garantissez-vous que deux sondes simultanées n'obtiennent jamais le même identifiant ?
4. Pourquoi ne jamais appeler `journaliser()` en tenant votre verrou ?
5. Une alerte invalide modifie-t-elle les compteurs ? Montrez-le.
6. `STATS` est-elle cohérente si une alerte arrive pendant la lecture ?
7. Quel est votre ordre global des verrous, et pourquoi rend-il l'interblocage impossible ?
8. Comment testez-vous le protocole sans réseau ?

### Messages de commit suggérés
- `feat(etat): add shared alert state with mutex-protected accessors (EX-13)`
- `docs(etat): document global lock order (EX-14)`
- `feat(protocole): parse commands and handle QUIT and unknown commands`
- `feat(protocole): implement ALERT with unique sequential ids`
- `feat(protocole): implement STATS`
- `test(protocole): add offline unit tests for malformed input (EX-11)`
- `feat(protocole): add LAST <k> bonus`

---

## Joseph — Security Engineer & QA Engineer

**Branche** : `feature/joseph-security` (livraison : `journal-thread-safe`, PR #32) · **État** : livré, en relecture 🔍

### Fichiers attribués
À créer : `journal.c`, `client.c`, `tests/scenario.sh`, preuves `tests/resultats.txt`, `tests/valgrind.txt`, extrait de journal. À compléter : `docs/SECURITY.md` (sections 2.3, politique de journalisation), `RAPPORT.md` §2.3, §4 (coordination), §7.
Ne pas modifier sans accord de l'équipe : `journal.h`, `net_util.h`, `commun.h`.

### Exigences du sujet
EX-15, EX-16, EX-17 ; recette 2.4 (T1 à T10) ; Valgrind (T10) ; `make tsan` ; registre des risques (J5).

### Signatures disponibles
```c
/* journal.h — à implémenter dans journal.c */
int  journal_ouvrir(const char *chemin);   /* 0 si OK, -1 sinon (errno) */
void journal_fermer(void);
void journaliser(const char *niveau, const contexte_client_t *ctx, const char *fmt, ...);

/* net_util.h — fournie par Marwan, à utiliser dans client.c */
int envoyer_tout(int fd, const char *buf, size_t len);   /* 0 si tout est envoyé, -1 sinon */
```
Usage imposé du client : `./client <ip> <port>` et `./client <ip> <port> -frag <n>` (morceaux de n octets, 100 ms entre deux).

### Ordre de développement conseillé
1. `journal.c` (EX-15) : le stub est remplacé automatiquement ; vérifier `make test-socle` (14/14).
2. `client.c` interactif (EX-16), puis `-frag` (EX-17).
3. `tests/scenario.sh` : T1, T3, T4, T5, T6, T8, T9 (réseau, testables tout de suite), puis T2, T7 quand le protocole de Samy est intégré, puis T10 sous Valgrind.
4. TSan et ASan sur la recette ; extrait de journal ≥ 30 lignes.
5. `docs/SECURITY.md`, rapport §4 et §7, question 2.

### Critères d'acceptation
- Journal : un mutex dédié, fichier **et** stderr, horodatage réentrant, aucune ligne entrelacée, contenu client neutralisé (aucune fausse entrée possible), politique d'échec d'écriture documentée.
- Client : bannière affichée, lignes envoyées avec `envoyer_tout()`, réponses affichées, sortie propre sur `BUSY` et à la fermeture par le serveur.
- `tests/scenario.sh` exécutable tel quel, sortie complète dans `tests/resultats.txt`, tous les tests de 2.4 automatisés, un test ignoré est affiché SKIP et jamais PASS.
- T10 : 0 octet perdu, aucun descripteur client ouvert ; TSan : 0 rapport.

### Tests à réaliser
T1 à T10 ; tests de robustesse supplémentaires (entrées malformées, falsification du journal) ; `make test`, Valgrind, `make tsan`.

### Livrables
`journal.c`, `client.c`, `tests/scenario.sh`, `tests/resultats.txt`, `tests/valgrind.txt`, extrait de journal, `docs/SECURITY.md`, rapport §2.3, §4, §7, question 2.

### Questions possibles de l'enseignant
1. Comment un attaquant pourrait-il fabriquer une fausse entrée de journal ? Que fait votre code ?
2. Pourquoi un mutex dédié au journal ? Que contient la section critique ?
3. Pourquoi `localtime` est-elle interdite dans un serveur multithread ?
4. Que signifient « All heap blocks were freed » et les descripteurs listés par Valgrind ?
5. ThreadSanitizer n'a rien signalé : est-ce une preuve ?
6. Comment le mode `-frag` prouve-t-il que le serveur reconstitue les lignes ?
7. Comment votre script évite-t-il les faux positifs liés aux temporisations ?
8. Que se passe-t-il si `soc.log` ne peut plus être écrit ?

### Messages de commit suggérés
- `feat(journal): implement thread-safe logging to file and stderr (EX-15)`
- `sec(journal): neutralise control characters in client data`
- `feat(client): implement interactive client (EX-16)`
- `feat(client): add -frag mode (EX-17)`
- `test(scenario): automate network tests T1 T4 T5 T6 T8 T9`
- `test(scenario): add T2 T3 T7 after protocol integration`
- `test(valgrind): add T10 and evidence`

---

## Travail commun

| Livrable | Contributeurs |
|---|---|
| `RAPPORT.md` | sections réparties (tableau en tête du rapport) |
| Relecture croisée (J4, grille 3.1) | Marwan relit Samy et Joseph ; Samy et Joseph relisent Marwan (#22) |
| Démonstration (2 tests tirés au sort) | n'importe quel membre doit pouvoir lancer n'importe quel test (#26) |
| Déclaration d'assistance | chacun pour son propre travail (#29) |
