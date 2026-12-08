# RAPPORT — SOC-Collect

**Workshop « Serveur TCP multithread sécurisé en C » · ESGI Lyon · Bachelor 3 · 2026-2027**
**Enseignant** : F. TCHENAR · **Thème** : A — SOC-Collect
**Équipe** : Marwan (Team Leader, réseau & concurrence) · Samy (protocole & état partagé) · Joseph (sécurité & recette)

> Le sujet prévoit un binôme ; l'équipe compte trois membres (organisation à faire valider par l'enseignant).
> Toutes les mesures et preuves citées proviennent de fichiers du dépôt générés par les scripts de recette, exécutés le 2026-12-07 dans un conteneur Ubuntu 24.04 (gcc 13.3.0, Valgrind 3.22.0, noyau WSL2 6.6.87.2, 12 CPU, 7,4 Gio de RAM).
> *Déclaration d'outils d'assistance : à compléter par l'équipe selon les règles de l'ESGI.*

---

## 1. Contexte

Un SOC (*Security Operations Center*) surveille le système d'information en temps réel. Ses sondes (IDS, pare-feu, antivirus, EDR) produisent des alertes qui doivent être **centralisées, numérotées sans ambiguïté, conservées pour l'investigation** et **résumées** pour les analystes.

SOC-Collect est ce point de collecte : un serveur TCP auquel chaque sonde se connecte et envoie des lignes `ALERT <niveau> <source> <message>`. Le serveur attribue un identifiant global unique, met à jour des compteurs par niveau, écrit l'alerte dans `soc.log` avec l'adresse de la sonde, et répond aux demandes `STATS` et `LAST` des analystes.

Les deux exigences métier critiques sont la **disponibilité** (une sonde ne doit pas pouvoir faire tomber le service des autres) et l'**intégrité** des données (deux sondes simultanées n'obtiennent jamais le même id ; le journal ne peut pas être falsifié par le contenu d'une alerte).

## 2. Architecture

### Choix : un thread par client

| Élément | Choix | Raison |
|---|---|---|
| Transport | TCP / IPv4, port 7000 | fiabilité et ordre des octets garantis ; le protocole texte se teste avec `nc` |
| Concurrence | 1 thread POSIX détaché par client | code séquentiel simple dans chaque session, isolation naturelle |
| Capacité | `MAX_CLIENTS` (défaut 4) + `BUSY` | borne la mémoire et le nombre de threads |
| État partagé | `etat.c`, variables `static`, 2 mutex | aucune donnée partagée accessible sans verrou |
| Journal | `journal.c`, mutex dédié, fichier + stderr | lignes jamais entrelacées, copie de secours |

Le **thread principal** ne fait que `accept()`, le contrôle de capacité (`etat_reserver_place`, test et incrément dans la même section critique) puis `pthread_create` + `pthread_detach`. Le contexte du client (`fd`, adresse, numéro de session) est alloué sur le tas et libéré par le thread lui-même, à son **point de sortie unique** (`goto fin` : `close`, `DISCONNECT`, `free`, libération de la place).

**Isolation des sessions** : chaque thread a son propre `tampon_ligne_t` sur sa pile ; une ligne malformée, géante ou une déconnexion brutale n'affecte que sa session. Seules trois ressources sont partagées, chacune derrière son mutex : `verrou_clients` (places), `verrou_etat` (id, compteurs, tampon LAST), `verrou_journal`. **Un seul verrou est tenu à la fois**, ce qui rend l'interblocage impossible ; l'ordre global `verrou_clients → verrou_etat → verrou_journal` est néanmoins écrit en tête de `etat.h` (EX-14). Aucun appel bloquant (`recv`, `send`, `sleep`) n'a lieu sous un verrou métier (EX-13).

**Avantages** : simplicité (chaque session se lit comme un programme séquentiel), isolation des sessions, parallélisme réel sur plusieurs cœurs, code facile à auditer.

**Limites** : chaque thread réserve 8 Mio de pile virtuelle et coûte une entrée de l'ordonnanceur ; au-delà de quelques centaines de sondes, le modèle devient coûteux (voir §6). Une connexion muette occupe une place jusqu'au délai d'inactivité. Alternatives : pool de threads avec file bornée, ou multiplexage `poll`/`epoll`.

Détails et diagrammes : [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## 3. Protocole implémenté

| Commande | Réponse | Erreurs |
|---|---|---|
| *(connexion)* | `HELLO SOC-Collect v1` | `BUSY` puis fermeture, sans thread |
| `ALERT <INFO\|WARN\|CRIT> <source> <message>` | `OK <id>` | `ERR 400 BAD_LEVEL`, `ERR 400 MISSING_ARG`, `ERR 400 BAD_SOURCE`* |
| `STATS` | `STATS total=<n> info=<n> warn=<n> crit=<n> actifs=<n>` | `ERR 400 TOO_MANY_ARGS`* |
| `QUIT` | `BYE` puis fermeture | `ERR 400 TOO_MANY_ARGS`* |
| `LAST <k>` (bonus, 1 ≤ k ≤ 10) | k lignes `#<id> <date> <NIVEAU> <source> <ip:port> <message>`, de la plus ancienne à la plus récente, puis `END` | `ERR 400 MISSING_ARG`, `ERR 400 BAD_ARG`* |
| autre / ligne vide | — | `ERR 400 UNKNOWN_CMD`, session maintenue |
| ligne > 255 octets utiles | — | `ERR 413 LINE_TOO_LONG`, resynchronisation, fermeture au 3e |
| octet nul dans la ligne | — | `ERR 400 BAD_CHAR`* |
| 60 s sans données | — | `ERR 408 TIMEOUT` puis fermeture |

\* motifs choisis par l'équipe, le sujet imposant seulement « une erreur explicite » (EX-11).

Règles : une commande par ligne terminée par `\n` (un `\r` final est ignoré), `MAX_LIGNE` = 256 octets `\n` compris, mots séparés par un espace, `source` de 1 à 32 caractères `[A-Za-z0-9_-]`, `message` = reste de la ligne. Une alerte refusée ne modifie aucun compteur. Spécification complète : [docs/PROTOCOL.md](docs/PROTOCOL.md).

## 4. Analyse de sécurité

Pour chaque menace du sujet (3.1) : scénario, contre-mesure, exigence, preuve réelle, risque résiduel. Les identifiants de tests renvoient à `tests/resultats.txt` (recette complète : **32 tests, 32 PASS, 0 FAIL, 0 SKIP**).

### 4.1 Débordement de tampon
- **Scénario** : lignes de 1 000 (T5) et 100 000 octets (C13) ; limites exactes 256/257 octets (C09).
- **Contre-mesure** : `recv()` ne lit jamais plus que la place libre de `tampon_ligne_t` (256 octets) ; au-delà, les octets sont jetés jusqu'au `\n` suivant dans le même tampon (mémoire bornée quelle que soit la taille), puis `ERR 413`. Au 3e dépassement, fermeture (C14).
- **Exigences** : EX-06, EX-07.
- **Preuve** : T5 `ERR 413 LINE_TOO_LONG` puis `STATS` traité ; C13 idem après 100 000 octets ; Valgrind `ERROR SUMMARY: 0 errors` ; ASan/UBSan : 0 rapport.
- **Risque résiduel** : une ligne sans fin envoyée lentement occupe la session jusqu'au délai d'inactivité.

### 4.2 Entrées malformées
- **Scénario** : 5 cas et plus : argument manquant (`ALERT INFO`), en trop (`STATS tout`), non numérique (`LAST abc`), négatif (`LAST -1`), octet nul (`STA\0TS`), niveau invalide, source invalide, ligne vide.
- **Contre-mesure** : découpage local (`mot_suivant`, pas de `strtok`), `strtol` avec contrôle de `errno`, `endptr` et bornes (pas de `atoi`), détection de l'octet nul par comparaison `strlen()` / longueur lue.
- **Exigence** : EX-11.
- **Preuve** : C01–C08 ; `make unit` (39 cas, 0 échec). Exemples réels : `ALERT` → `ERR 400 MISSING_ARG` ; `STATS tout` → `ERR 400 TOO_MANY_ARGS` ; `LAST -1` → `ERR 400 BAD_ARG` ; `STA\0TS` → `ERR 400 BAD_CHAR` ; `ALERT DEBUG ids-01 msg` → `ERR 400 BAD_LEVEL`.
- **Risque résiduel** : faible.

### 4.3 Saturation des connexions
- **Scénario** : `max_clients + 2` connexions maintenues (T6) ; 200 connexions (§6).
- **Contre-mesure** : check-then-act atomique dans `etat_reserver_place()` ; `BUSY\n`, fermeture immédiate, **aucun thread créé**, refus journalisé.
- **Exigence** : EX-04.
- **Preuve** : T6 : exactement 2 `BUSY`, `ps -o nlwp=` = **5** (1 + 4) pendant la saturation, client C sorti avec le code 2, `actifs=1` après fermeture (la session de contrôle elle-même). Journal :
  ```text
  2026-12-07T17:53:42 [WARN] s=10 127.0.0.1:48676 BUSY refuse (serveur plein)
  2026-12-07T17:53:42 [WARN] s=11 127.0.0.1:48678 BUSY refuse (serveur plein)
  ```
- **Risque résiduel** : MAX_CLIENTS limite l'impact sans l'empêcher (question 1) ; la limite par IP (bonus, testée en B2) est désactivée par défaut.

### 4.4 Connexion muette (type Slowloris)
- **Scénario** : connexion sans rien envoyer (T8).
- **Contre-mesure** : `SO_RCVTIMEO` = 60 s ; à l'expiration, `ERR 408 TIMEOUT` puis fermeture. `SO_SNDTIMEO` = 10 s contre un client qui ne lit plus.
- **Exigence** : EX-10.
- **Preuve** : T8 : `ERR 408 TIMEOUT` reçu après **60,4 s** (mesure côté client) ;
  ```text
  2026-12-07T17:54:40 [WARN] s=1 127.0.0.1:51554 TIMEOUT inactivite > 60 s
  ```
- **Risque résiduel** : `SO_RCVTIMEO` est un délai **par `recv()`** ; un client qui envoie 1 octet toutes les 59 s n'est jamais déconnecté. Correction : échéance absolue par ligne (`poll` avec temps restant).

### 4.5 Condition de course
- **Scénario** : 4 sondes envoient chacune 100 `ALERT` au même instant (T7).
- **Contre-mesure** : id, compteurs et tampon LAST modifiés dans **une seule** section critique (`etat_enregistrer_alerte`).
- **Exigence** : EX-13.
- **Preuve** : T7 : **400 OK, 400 id distincts, STATS total +400**. `make test-tsan` : recette sous ThreadSanitizer, **0 rapport** (`tests/tsan.txt`). Extrait commenté de `etat.h` :
  ```c
  /*     verrou_clients  ->  verrou_etat  ->  verrou_journal
   * Règle 1 (appliquée partout) : on ne tient JAMAIS deux verrous en même temps. */
  ```
- **Risque résiduel** : TSan ne voit que les entrelacements exécutés ; la garantie repose aussi sur la relecture.

### 4.6 Interblocage
- **Scénario** : deux fonctions qui prendraient deux verrous en ordre inverse.
- **Contre-mesure** : aucune fonction ne tient deux verrous ; `journaliser()` est appelée après le relâchement de `verrou_etat` ; ordre global documenté.
- **Exigence** : EX-14.
- **Preuve** : lecture de `etat.c`, `journal.c`, `protocole.c` ; TSan (détecteur d'inversion d'ordre de verrous) : 0 rapport.

### 4.7 Arrêt brutal du serveur (SIGPIPE)
- **Scénario** : le client ferme pendant que le serveur écrit (T9, C16 : 5 000 `LAST 10` puis FIN, client tué pendant que le serveur est bloqué dans `send()`).
- **Contre-mesure et justification (EX-09)** : **les deux** mécanismes. `sigaction(SIGPIPE, SIG_IGN)` protège tout le processus, y compris d'éventuels futurs appels d'écriture ; `MSG_NOSIGNAL` sur chaque `send()` protège même si un module réactivait SIGPIPE. `MSG_NOSIGNAL` n'existant pas partout (macOS), `SIG_IGN` garantit la portabilité.
- **Preuve** : C16 : `send errno=32` (EPIPE) journalisé, session fermée, serveur toujours actif. **Contre-expérience** (`make sigpipe`, `tests/sigpipe.txt`) : la même copie compilée **sans** les deux protections **meurt** sur ce scénario, sans aucune ligne de journal ; le serveur du dépôt survit :
  ```text
  2026-12-07T17:54:00 [WARN] s=43 127.0.0.1:51962 send errno=32
  ```
- **Risque résiduel** : aucun identifié.

### 4.8 Fuites de descripteurs et de mémoire
- **Scénario** : 20 connexions sous `valgrind --leak-check=full --track-fds=yes` : 8 nominales, 6 simultanées dont 2 `BUSY`, 3 en erreur (commande inconnue, 3 lignes trop longues, octet nul), 3 coupures brutales, puis arrêt propre (SIGINT) (T10).
- **Contre-mesure** : point de sortie unique `fin:` dans `gerer_client` ; libération par le thread principal en cas d'échec de `malloc`/`pthread_create`.
- **Exigence** : EX-12.
- **Preuve** (`tests/valgrind.txt`) : `total heap usage: 26 allocs, 26 frees` · `All heap blocks were freed -- no leaks are possible` · `FILE DESCRIPTORS: 3 open (3 std) at exit` · `ERROR SUMMARY: 0 errors`. C17 : au repos, une seule socket (l'écoute) dans `/proc/<pid>/fd`.

### 4.9 Falsification du journal
- **Scénario** : `ALERT CRIT inject-01 debut\r2026-01-01T00:00:00 [INFO] s=0 FAUSSE-ENTREE\033[31m` (C15).
- **Contre-mesure** : avant écriture, tout octet de contrôle, non ASCII ou `\` est réécrit en `\xNN` ; `localtime_r` ; mutex dédié.
- **Exigence** : EX-15.
- **Preuve** : la ligne reste unique et lisible, aucune fausse entrée, aucun octet `\r` ni ESC dans le fichier :
  ```text
  [CRIT] s=41 127.0.0.1:50748 ALERT id=407 source=inject-01 msg=debut\x0d2026-01-01T00:00:00 [INFO] s=0 FAUSSE-ENTREE\x1b[31m
  ```
- **Risque résiduel** : le fichier lui-même n'est pas protégé contre un administrateur local (pas d'intégrité cryptographique).

## 5. Questions

**1. Pourquoi MAX_CLIENTS limite-t-il l'impact d'une saturation sans l'empêcher ? Que se passe-t-il pour les utilisateurs légitimes quand le serveur répond BUSY ?**

`MAX_CLIENTS` borne les ressources que le serveur accepte d'engager : au-delà de la limite, aucun thread n'est créé et la mémoire reste maîtrisée (T6 : 5 threads pour 4 clients et 2 refus). Le serveur ne s'effondre donc pas : il reste capable de servir les sessions déjà ouvertes. Mais la limite ne distingue pas un attaquant d'une sonde légitime : un attaquant qui ouvre `MAX_CLIENTS` connexions muettes occupe toutes les places jusqu'au délai d'inactivité, et recommence. Pendant ce temps, chaque sonde légitime qui se connecte reçoit `BUSY` et est déconnectée : ses alertes sont **perdues** si elle ne les met pas en file d'attente pour les renvoyer plus tard. La saturation est ainsi transformée en déni de service **contrôlé** plutôt qu'en plantage. Pour l'empêcher réellement, il faut identifier la source : limite par IP (bonus implémenté), délai d'inactivité plus court, liste blanche des sondes, authentification, et supervision du taux de `BUSY`.

**2. Quelle information votre journal permet-il de reconstituer après un incident ? Qu'est-ce qui manque pour une investigation sérieuse ?**

Le journal permet de reconstituer la chronologie complète de chaque session : horodatage à la seconde, numéro de session, IP et port de la sonde, connexion (`CONNECT`), chaque alerte avec son id, sa source et son message, chaque erreur de protocole avec la ligne fautive, les lignes trop longues, les refus `BUSY`, les délais d'inactivité et la cause de chaque déconnexion. On peut ainsi relier une alerte à la connexion qui l'a émise, repérer un hôte qui sature le service ou envoie des données malformées. Pour une investigation sérieuse, il manque : l'**authentification** de l'émetteur (une IP n'identifie pas une sonde et peut être usurpée), une **intégrité** vérifiable (chaînage de hachés, signature, export immédiat vers un SIEM ou un stockage non modifiable), une **horloge synchronisée** (NTP) et plus précise (millisecondes, fuseau explicite), la **rotation et la conservation** du fichier, et une centralisation hors de la machine du serveur.

**3. Citez deux faiblesses qui restent dans votre serveur et ce qu'il faudrait pour les corriger.**

*Faiblesse 1 — absence de chiffrement et d'authentification.* Les alertes circulent en clair : un attaquant sur le réseau peut les lire, les modifier ou en injecter de fausses en se faisant passer pour une sonde, ce qui fausse les statistiques et peut masquer une vraie attaque. Correction : TLS 1.3 avec **authentification mutuelle** (un certificat par sonde, OpenSSL), et filtrage réseau du port.

*Faiblesse 2 — Slowloris lent et absence de limite par IP par défaut.* `SO_RCVTIMEO` réarme son délai à chaque octet reçu : un client qui envoie un octet toutes les 59 s garde sa place indéfiniment, et quelques hôtes suffisent à occuper `MAX_CLIENTS`. Correction : échéance absolue par ligne ou par session (boucle `poll` avec temps restant), activation de la limite par IP (`./serveur 7000 50 5`), et à plus grande échelle un modèle `epoll` où une connexion inactive ne coûte presque rien.

## 6. Mesures de capacité

Procédure (`tests/capacite.sh`, `tests/capacite.txt`) : pour chaque palier, le serveur est lancé avec `max_clients = N`, `N − 1` sessions muettes occupent les places, la dernière place mesure 50 allers-retours `STATS` (horloge `$EPOCHREALTIME` de bash, sans fork), puis on relève `ps -o nlwp=,rss=,vsz=` et on tente 2 connexions supplémentaires. Pile par thread : `ulimit -s` = **8 192 Kio**. Au repos : RSS 1,5 Mio, VSZ 2,6 Mio.

| max_clients | Sessions | Threads | RSS | VSZ | VSZ théorique (threads − 1) × 8 Mio | BUSY / 2 | STATS moy. / max |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| 4 | 4 | 5 | 1,5 Mio | 34,7 Mio | 32 Mio | 2 | 0,167 / 0,235 ms |
| 50 | 50 | 51 | 1,8 Mio | 402,8 Mio | 400 Mio | 2 | 0,166 / 0,207 ms |
| 200 | 200 | 201 | 5,0 Mio | 1 603,4 Mio | 1 600 Mio | 2 | 0,184 / 0,363 ms |

**Interprétation.** La **mémoire virtuelle** (VSZ) suit presque exactement la théorie du cours : chaque thread réserve 8 Mio d'espace d'adressage pour sa pile, plus ~2,7 Mio pour le programme et les bibliothèques. Cette réservation n'est qu'une **promesse** : le noyau n'attribue une page physique que lorsqu'elle est touchée. La **mémoire résidente** (RSS), qui mesure la RAM réellement utilisée, ne passe que de 1,5 à 5,0 Mio pour 200 sessions, soit environ **18 Kio par thread** (quelques pages de pile, le tampon de 256 octets, le tampon de réponse de 4 Kio, le contexte). L'écart VSZ/RSS est donc normal. Sur 64 bits, l'espace d'adressage n'est pas la limite ; les vraies limites du modèle sont le nombre maximal de threads (`ulimit -u`, `threads-max`), le coût d'ordonnancement et, sur 32 bits ou avec `vm.overcommit_memory=2`, la VSZ elle-même. Le temps de réponse ressenti reste stable (~0,17–0,18 ms) jusqu'à 200 sessions muettes, car les threads inactifs dorment dans `recv()` sans consommer de CPU. Le refus `BUSY` fonctionne à tous les paliers (2/2). Le palier 200 a pu être mesuré sans risque sur la machine de test.

## 7. Registre des risques

Probabilité (P) et impact (I) de 1 à 4 ; criticité = P × I.

| # | Risque | P | I | Criticité | Mesure proposée | Priorité |
|:-:|---|:-:|:-:|:-:|---|:-:|
| 1 | Injection de fausses alertes / écoute (ni TLS ni authentification) | 3 | 4 | **12** | TLS mutuel, un certificat par sonde, port filtré | 1 |
| 2 | Saturation volontaire ou Slowloris lent occupant toutes les places | 3 | 3 | **9** | Limite par IP, échéance absolue par ligne, supervision du taux de BUSY | 2 |
| 3 | Arrêt du serveur = point unique de défaillance, alertes perdues | 2 | 4 | **8** | Supervision + redémarrage automatique (systemd), sondes avec file d'attente locale, 2e instance | 3 |
| 4 | Perte ou altération du journal (disque plein, modification locale) | 2 | 3 | **6** | Rotation, export syslog/SIEM en temps réel, droits restreints, chaînage de hachés | 4 |
| 5 | Montée en charge au-delà de quelques centaines de sondes | 2 | 3 | **6** | Pool de threads avec file bornée ou `epoll` ; mesures de charge avant extension | 5 |

---

## 8. Note de synthèse — à l'attention du DSI

**Objet : déploiement interne du collecteur d'alertes SOC-Collect**

**Contexte.** Le SOC doit centraliser les alertes de ses sondes de sécurité (IDS, pare-feu, antivirus) pour les numéroter, les conserver et donner aux analystes des statistiques en temps réel. SOC-Collect est un prototype de ce service, développé et testé en interne.

**Choix d'architecture.** Chaque sonde connectée est servie par son propre fil d'exécution (« un thread par client »). Ce modèle est simple à écrire, à contrôler et à auditer, et il **isole** les sondes : une sonde défaillante ou malveillante n'affecte que sa propre connexion. Le nombre de connexions simultanées est plafonné ; au-delà, le serveur refuse poliment (`BUSY`) au lieu de s'effondrer. Les données partagées (numéros d'alerte, compteurs, journal) sont protégées contre les accès simultanés. La limite du modèle est son coût quand le nombre de sondes dépasse quelques centaines ; il faudrait alors une architecture plus économe (pool de threads, multiplexage).

**Capacité mesurée** (machine de test, 12 cœurs, 7,4 Gio) :

| Sondes simultanées | Mémoire réellement utilisée | Temps de réponse | Refus au-delà de la limite |
|:-:|:-:|:-:|:-:|
| 4 | 1,5 Mio | 0,17 ms | oui (2/2) |
| 50 | 1,8 Mio | 0,17 ms | oui (2/2) |
| 200 | 5,0 Mio | 0,18 ms | oui (2/2) |

La recette (32 scénarios dont attaques par saturation, données malformées, déconnexions brutales) passe intégralement ; aucune fuite mémoire ni erreur de concurrence n'a été détectée par les outils d'analyse.

**Risques opérationnels.**

| Risque | Criticité (/16) |
|---|:-:|
| Fausses alertes ou interception : communications non chiffrées ni authentifiées | 12 |
| Saturation volontaire des connexions | 9 |
| Arrêt du serveur unique : alertes perdues | 8 |
| Perte ou altération du journal | 6 |
| Montée en charge au-delà de 200 sondes | 6 |

**Recommandations.**
1. Chiffrer et authentifier les échanges (TLS avec un certificat par sonde) — effort **fort**.
2. Superviser le service et le redémarrer automatiquement ; alerter sur le taux de refus — effort **faible**.
3. Activer la limite de connexions par adresse et le délai par ligne — effort **faible**.
4. Exporter le journal en temps réel vers le SIEM, avec rotation et conservation — effort **moyen**.
5. Avant d'étendre au-delà de 200 sondes, passer à un modèle à pool de threads — effort **fort**.

**Décision demandée : déployer sous condition.** Pilote limité au réseau d'administration isolé (≤ 50 sondes) dès que les recommandations 2 et 3 sont en place ; extension au reste du SI conditionnée à la recommandation 1.
