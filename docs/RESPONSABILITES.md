# Fiches de mission

> Le sujet prévoit un **binôme** (développeur A « Réseau & concurrence », développeur B « Protocole & recette »). L'équipe compte **trois** membres : la partie B est répartie entre Samy (protocole, état) et Joseph (journal, client, recette). **Cette organisation à trois doit être validée par l'enseignant** ; elle ne l'est pas à ce jour à notre connaissance.
>
> Le code a été préparé localement. **Chaque membre doit le relire, le comprendre, l'adapter si besoin, le tester et le publier lui-même** depuis son compte. L'enseignant interroge individuellement : un membre incapable d'expliquer une partie perd les points correspondants.

---

## Marwan — Team Leader, Lead Developer & Network Architect

**Branche** : `feature/marwan-network`

### Fichiers attribués
`commun.h`, `serveur.c`, `net_util.c`, `net_util.h`, `Makefile`, `.github/workflows/ci.yml`, `docker/Dockerfile`, `tests/capacite.sh`, `README.md`, `.gitignore`, `.gitattributes`, `.editorconfig`, partie « places » de `etat.c` (`etat_reserver_place`, `etat_liberer_place`, `etat_attendre_fin_sessions`).

### Exigences
EX-01, EX-02, EX-03, EX-04, EX-05, EX-06, EX-07, EX-08, EX-09, EX-10, EX-12 ; bonus SIGINT et limite par IP.

### Missions
1. Administration GitHub : permissions, protection de `main`, labels, jalons, revue et fusion des PR ([GITHUB_SETUP.md](GITHUB_SETUP.md)).
2. Socket d'écoute, boucle `accept()`, contrôle de capacité, création/détachement des threads.
3. Flux TCP : `lire_ligne`, `envoyer_tout`, `repondre`.
4. Durcissement réseau : SIGPIPE, délais, arrêt propre.
5. Intégration de `traiter_commande()` dans `gerer_client()`.
6. Mesures de capacité (J5), partie architecture du rapport (D1, D2).

### Fonctions à maîtriser ligne par ligne
`main`, `creer_socket_ecoute`, `installer_signaux`, `sur_signal_arret`, `refuser`, `gerer_client`, `poser_delais`, `lire_entier`, `lire_ligne`, `extraire_ligne`, `envoyer_tout`, `repondre`, `etat_reserver_place`, `etat_liberer_place`, `etat_attendre_fin_sessions`.

### Tests associés
T1, T4, T5, T6, T8, T9, T10, C09, C10, C12, C13, C14, C16, C17, C18, B2, B3 ; `make capacite`.

### Livrables
Serveur fonctionnel, Makefile (`all`, `clean`, `tsan`), CI, README, `tests/capacite.txt`, sections 2 et 6 du rapport, note DSI (relecture).

### Critères de validation
- `make` : zéro avertissement ; `make test` : T1, T4, T5, T6, T8, T9, T10 PASS.
- Sait démontrer en direct le 5e `nc` qui reçoit BUSY et `ps -o nlwp= -p <pid>`.

### Dépendances
- Reçoit de Samy : `traiter_commande()` (contrat figé en J0), fonctions `etat_*` des alertes.
- Reçoit de Joseph : `journaliser()`, client `-frag` pour T4.
- Fournit à tous : `commun.h`, `net_util`, la CI.

### Checklist
- [ ] Relu et compris `serveur.c` et `net_util.c` en entier
- [ ] Sait expliquer pourquoi le contexte est alloué par `malloc` et non `&fd`
- [ ] Sait expliquer le check-then-act et où il se trouve
- [ ] Sait expliquer pourquoi `etat_liberer_place` est la dernière instruction du thread
- [ ] A lancé `make test` et `make capacite` lui-même
- [ ] Permissions GitHub configurées et vérifiées
- [ ] Rapport : architecture, mesures, note DSI relues

### Questions possibles de l'enseignant
1. Pourquoi ne pas passer `&fd` à `pthread_create` ?
2. Que se passe-t-il si `pthread_create` échoue ? Qui libère quoi ?
3. Pourquoi `pthread_detach` ? Que se passerait-il sans ?
4. Montrez où se trouvent le test et l'incrément de `nb_clients`. Pourquoi dans la même section critique ?
5. `lire_ligne` reçoit `"PI"`, `"NG\nTI"`, `"ME\n"` : déroulez l'algorithme.
6. Que fait le serveur avec une ligne de 100 000 octets ? Quelle mémoire utilise-t-il ?
7. Pourquoi `MSG_NOSIGNAL` **et** `SIG_IGN` ?
8. Un client envoie un octet toutes les 59 s : que se passe-t-il ? Comment corriger ?
9. Pourquoi le gestionnaire de SIGINT appelle-t-il `shutdown()` et pas `close()` ou `printf()` ?
10. Pourquoi la VSZ fait 1,6 Gio à 200 clients alors que la RSS fait 5 Mio ?

---

## Samy — Backend Developer & SOC Protocol Engineer

**Branche** : `feature/samy-protocol`

### Fichiers attribués
`protocole.c`, `protocole.h`, `etat.c` (partie alertes), `etat.h`, `tests/test_protocole.c`, [PROTOCOL.md](PROTOCOL.md).

### Exigences
EX-11, EX-13, EX-14 ; commandes ALERT, STATS, QUIT ; bonus LAST.

### Missions
1. Analyse stricte des commandes, sans `strtok` ni `atoi`.
2. `ALERT` : niveaux, source (1–32 car.), message = reste de la ligne, id unique.
3. `STATS` : instantané cohérent des compteurs.
4. `QUIT` : `BYE` + `ACTION_FERMER`.
5. État partagé : mutex, ordre des verrous documenté en tête de `etat.h`.
6. Bonus `LAST <k>` : tampon circulaire de 10 alertes.
7. Tests métier hors réseau (`make unit`), partie protocole du rapport.

### Fonctions à maîtriser
`traiter_commande`, `mot_suivant`, `cmd_alert`, `cmd_stats`, `cmd_last`, `analyser_niveau`, `source_valide`, `ecrire`, `erreur`, `assainir`, `etat_enregistrer_alerte`, `etat_lire_stats`, `etat_dernieres_alertes`, `etat_nom_niveau`.

### Tests associés
`make unit` (39 cas), T2, T3, T7, C01 à C08, B1.

### Livrables
Protocole complet, `docs/PROTOCOL.md`, partie 3 du rapport.

### Critères de validation
- `make unit` : 0 échec ; T7 : 400 OK et 400 id distincts.
- Sait dérouler `cmd_alert` sur `ALERT  INFO x y` (double espace).

### Dépendances
- Utilise `journaliser()` (Joseph) — jamais en tenant `verrou_etat`.
- Fournit `traiter_commande()` à Marwan (contrat d'interface).

### Checklist
- [ ] Relu et compris `protocole.c` et `etat.c` en entier
- [ ] Sait expliquer pourquoi `strtok` est interdit et ce que fait `mot_suivant`
- [ ] Sait expliquer pourquoi deux sondes ne peuvent pas obtenir le même id
- [ ] Sait expliquer l'indice `(anneau_debut + premier + i) % LAST_MAX`
- [ ] A lancé `make unit` et T7
- [ ] PROTOCOL.md relu

### Questions possibles de l'enseignant
1. Pourquoi `strtok` pose-t-il problème dans un serveur multithread ?
2. Que retourne `strtol("12abc", ...)` ? Comment détectez-vous l'erreur ?
3. Pourquoi l'id et les compteurs sont-ils modifiés sous le **même** verrou ?
4. Pourquoi `journaliser()` est-elle appelée **après** `pthread_mutex_unlock` ?
5. Une alerte invalide modifie-t-elle les compteurs ? Montrez-le.
6. `STATS` lit deux verrous : la réponse est-elle cohérente ? Dans quel sens ?
7. Comment le tampon circulaire écrase-t-il la plus ancienne alerte ?
8. Comment testez-vous le protocole sans réseau ?

---

## Joseph — Security Engineer & QA Engineer

**Branche** : `feature/joseph-security`

### Fichiers attribués
`journal.c`, `journal.h`, `client.c`, `tests/scenario.sh`, `tests/tsan.sh`, preuves `tests/resultats.txt`, `tests/valgrind.txt`, `tests/tsan.txt`, `tests/extrait_soc.log`, [SECURITY.md](SECURITY.md).

### Exigences
EX-15, EX-16, EX-17 ; recette T1 à T10 ; audit Valgrind et TSan.

### Missions
1. Journal thread-safe, horodaté (`localtime_r`), neutralisation des caractères de contrôle.
2. Client interactif et mode `-frag <n>` (100 ms entre fragments).
3. Recette automatisée reproductible, tests de robustesse, saturation, concurrence.
4. Audit mémoire (Valgrind), concurrence (TSan), ASan/UBSan.
5. Registre des risques et partie sécurité du rapport (D3).

### Fonctions à maîtriser
`journaliser`, `journal_neutraliser`, `journal_ouvrir`, `journal_fermer` ; client : `main`, `envoyer_ligne`, `afficher_reception` ; tous les tests de `scenario.sh`.

### Tests associés
Tous ; en particulier T7, T9, T10, C15, C16, C19.

### Livrables
Client, journal, script de recette et ses sorties, partie 4 et 7 du rapport.

### Critères de validation
- `make test` : 32/32 PASS ; `make test-tsan` : 0 rapport ; `tests/valgrind.txt` : 0 octet perdu, 3 descripteurs (standard) à la sortie.
- Sait démontrer la neutralisation d'une fausse ligne de journal.

### Dépendances
- `journaliser()` est utilisée par tous les modules : son prototype est figé.
- Le client réutilise `envoyer_tout()` de Marwan.

### Checklist
- [ ] Relu et compris `journal.c`, `client.c`, `scenario.sh`
- [ ] Sait expliquer pourquoi `localtime` est interdite
- [ ] Sait expliquer pourquoi le formatage se fait **avant** de prendre le verrou
- [ ] Sait expliquer pourquoi un shell non interactif ignore SIGINT pour les tâches de fond (test T9)
- [ ] A lancé `make test`, `make valgrind`, `make test-tsan`
- [ ] SECURITY.md et registre des risques relus

### Questions possibles de l'enseignant
1. Comment un attaquant pourrait-il fabriquer une fausse entrée de journal ? Que fait votre code ?
2. Pourquoi un mutex dédié au journal, et pourquoi la section critique est-elle si courte ?
3. Que signifie « All heap blocks were freed » et « 3 open (3 std) » dans le rapport Valgrind ?
4. ThreadSanitizer n'a rien signalé : est-ce une preuve ? Pourquoi ?
5. Comment le mode `-frag` prouve-t-il que le serveur reconstitue les lignes ?
6. Comment votre script évite-t-il les faux positifs liés aux temporisations ?
7. Que se passe-t-il si `soc.log` ne peut plus être écrit ?

---

## Travail commun

| Livrable | Contributeurs |
|---|---|
| `RAPPORT.md` | les trois (sections réparties ci-dessus) |
| Relecture croisée (J4, grille 3.1) | Marwan relit Samy et Joseph ; Samy relit Marwan ; Joseph relit Marwan |
| Démonstration (2 tests tirés au sort) | n'importe quel membre doit pouvoir lancer n'importe quel test |
