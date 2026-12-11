# RAPPORT — SOC-Collect

**Workshop « Serveur TCP multithread sécurisé en C » · ESGI Lyon · Bachelor 3 · 2026-2027**
**Enseignant** : F. TCHENAR · **Thème** : A — SOC-Collect
**Équipe** : Marwan (Team Leader, réseau & concurrence) · Samy (protocole & état partagé) · Joseph (sécurité & recette)

> [!IMPORTANT]
> **Document collaboratif en préparation.** Chaque section indique son rédacteur. Les sections marquées ✍️ sont **à rédiger** ; ne compléter qu'avec des résultats réellement obtenus sur la version testée, en citant le fichier de preuve.

| § | Section | Rédacteur | État |
|:-:|---|---|:-:|
| 1 | Contexte | Marwan | ✅ rédigé, à relire |
| 2 | Architecture | Marwan | ✅ réseau, état partagé (§2.2) et journal (§2.3) rédigés |
| 3 | Protocole implémenté | Samy | ✅ rédigé, à relire par Samy |
| 4 | Analyse de sécurité (menaces + preuves) | Joseph (coordination), chacun pour son périmètre | ✅ réseau, protocole et journal rédigés |
| 5 | Réponses aux trois questions | équipe | 🟡 questions 2 et 3 rédigées ; question 1 (Marwan) à rédiger |
| 6 | Mesures de capacité | Marwan | ✅ mesuré sur la version complète, à relire |
| 7 | Registre des risques | Joseph | ✅ rédigé, à relire |
| 8 | Note de synthèse DSI (une page) | Marwan, relue par tous | ✍️ |

> Le sujet prévoit un binôme ; l'équipe compte trois membres (organisation à faire valider par l'enseignant).

> **Déclaration d'utilisation d'outils d'assistance** — *à valider et compléter selon les règles de l'ESGI.* Proposition de rédaction (Marwan) : « Une première version complète du projet (code, tests, documentation) a été produite avec un assistant IA (Claude Code) et publiée depuis le compte de Marwan (PR #30, commit `04b9c28`). Elle a ensuite été retirée de la version courante : le socle réseau conservé, l'outillage et la documentation proviennent de cette assistance et sont repris par Marwan. Pour la partie de Joseph, une première version de `journal.c` a été proposée par Joseph (PR #32, commit `7be3b88`) ; elle a ensuite été corrigée et complétée, avec `client.c`, `tests/test_journal.c`, `tests/scenario.sh`, les preuves et les sections de Joseph de ce rapport, avec un assistant IA (Claude Code) à la demande de Marwan. Pour la partie de Samy, aucune contribution de code n'avait été poussée ; `etat.h`, `etat.c`, `protocole.c`, `tests/test_protocole.c`, la documentation du protocole et les sections de Samy de ce rapport ont été écrits avec un assistant IA (Claude Code) à la demande de Marwan et publiés depuis son compte (branche `feature/samy-protocol`). Ils ne sont pas présentés comme le travail personnel de Samy, qui doit les relire et pouvoir les expliquer. » Samy et Joseph complètent pour leur propre travail.

---

## 1. Contexte

*Rédacteur : Marwan.*

Un SOC (*Security Operations Center*) surveille le système d'information en temps réel. Ses sondes (IDS, pare-feu, antivirus, EDR) produisent des alertes qui doivent être **centralisées, numérotées sans ambiguïté, conservées pour l'investigation** et **résumées** pour les analystes.

SOC-Collect est ce point de collecte : un serveur TCP auquel chaque sonde se connecte pour envoyer ses alertes ; le serveur leur attribue un identifiant global unique, tient des compteurs par niveau, journalise chaque alerte avec l'adresse de la sonde et répond aux demandes de statistiques des analystes.

Les deux exigences métier critiques sont la **disponibilité** (une sonde ne doit pas pouvoir faire tomber le service des autres) et l'**intégrité** des données (deux sondes simultanées n'obtiennent jamais le même identifiant ; le journal ne peut pas être falsifié par le contenu d'une alerte).

## 2. Architecture

### 2.1 Socle réseau — *rédacteur : Marwan*

| Élément | Choix | Raison |
|---|---|---|
| Transport | TCP / IPv4, port 7000 | fiabilité et ordre des octets garantis ; protocole texte testable avec `nc` |
| Concurrence | 1 thread POSIX détaché par client | code séquentiel simple dans chaque session, isolation naturelle |
| Capacité | `MAX_CLIENTS` (défaut 4) + `BUSY` | borne la mémoire et le nombre de threads |
| Places de connexion | `serveur.c`, `verrou_clients`, variables `static` | test et incrément dans la même section critique (EX-04) |
| Point de jonction | `traiter_commande()` (`protocole.h`) | contrat d'interface du sujet : réseau et métier développés en parallèle |

Le **thread principal** ne fait que `accept()`, la réservation d'une place (test et incrément sous `verrou_clients`) puis `pthread_create` + `pthread_detach`. Au-delà de la limite, il répond `BUSY` et ferme **sans créer de thread**. Le contexte du client (`fd`, adresse, numéro de session) est alloué sur le tas et libéré par le thread lui-même, à son **point de sortie unique** (`goto fin` : `close`, `DISCONNECT`, `free`, libération de la place).

**Isolation des sessions** : chaque thread possède son propre tampon de ligne (`tampon_ligne_t`) sur sa pile ; une ligne géante, un client muet ou une déconnexion brutale n'affectent que sa session. `verrou_clients` n'est jamais tenu pendant un appel bloquant ni pendant un appel à un autre module.

**Avantages** : simplicité, isolation, parallélisme réel, code facile à auditer.
**Limites** : 8 Mio de pile virtuelle réservés par thread et une entrée de l'ordonnanceur par session ; une connexion muette occupe une place jusqu'au délai d'inactivité. Alternatives : pool de threads avec file bornée, multiplexage `poll`/`epoll`.

Détails et diagrammes : [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

### 2.2 État partagé et mutex — *rédacteur : Samy*

- **Données partagées** (toutes `static` dans `etat.c`, EX-13) : dernier identifiant attribué, nombre d'alertes par niveau, tampon circulaire des 10 dernières alertes (bonus `LAST`). Aucune autre variable partagée dans `protocole.c`.
- **Un seul verrou métier**, `verrou_etat`. `etat_enregistrer_alerte()` fait l'attribution de l'identifiant, l'incrément du compteur et l'écriture dans l'historique **dans la même section critique** : deux sondes simultanées ne peuvent pas obtenir le même identifiant (P12 : 8 000 alertes concurrentes, 8 000 identifiants distincts et consécutifs ; T7). `etat_lire_compteurs()` copie tous les compteurs sous ce verrou : `STATS` est un instantané cohérent, `total = info + warn + crit` même pendant des écritures (P13).
- **Ordre global des verrous** (EX-14, en tête de `etat.h`) : `verrou_clients` → `verrou_etat` → `g_mutex` (journal). En pratique **aucun chemin ne tient deux verrous** : sous `verrou_etat`, uniquement des copies en mémoire ; `journaliser()` et `serveur_clients_actifs()` sont appelées après sa libération. Sans attente circulaire possible, l'interblocage est impossible.
- **Aucun appel bloquant sous verrou** (EX-13) : la validation et la copie des chaînes se font avant de prendre le verrou ; la section critique ne contient ni E/S, ni allocation, ni appel à un autre module.
- **Preuve** : contre-expérience — sans le verrou dans `etat_enregistrer_alerte()`, P12 et P13 échouent (doublons, instantanés incohérents) et ThreadSanitizer signale une *data race* dans `etat.c`.

### 2.3 Journalisation — *rédacteur : Joseph*

- **Format** (EX-15) : `2026-12-07T14:03:12 [WARN] s=12 127.0.0.1:51368 BUSY refuse` — heure locale par `localtime_r()` (réentrante ; `localtime()` renvoie un tampon statique partagé par tous les threads), niveau, numéro de session, IP:port obtenus par `inet_ntop()` et `ntohs()` depuis `contexte_client_t`. Un événement sans session s'écrit `s=- serveur`.
- **Mutex dédié** `g_mutex` : la ligne est entièrement préparée hors verrou (formatage borné, neutralisation, horodatage), puis écrite d'un seul `fputs` dans `soc.log` et d'un seul `fputs` sur stderr sous le mutex. Aucune ligne ne peut donc être entrelacée (J09 : 8 threads × 2 000 lignes intactes). Aucun autre verrou n'est pris sous `g_mutex` : c'est toujours le dernier verrou de l'ordre global, ce qui exclut tout interblocage qui le ferait intervenir.
- **Neutralisation** : tout octet de contrôle (dont `\n`, `\r`, ESC), non ASCII ou `\` devient `\xNN`. Un client ne peut ni créer une fausse ligne, ni imiter une séquence d'échappement du journal (J04, S2).
- **Échec d'écriture** : le serveur continue, l'événement reste sur stderr, un avertissement est émis au premier échec puis tous les 100 (J06, J10 avec `/dev/full`). Le fichier est créé en 0600, sans suivre de lien symbolique (J07).

Détails : [docs/ARCHITECTURE.md §7](docs/ARCHITECTURE.md#7-journalisation), [docs/SECURITY.md §2.3](docs/SECURITY.md#23-journal-et-client--joseph).

## 3. Protocole implémenté

*Rédacteur : Samy* — protocole final ; spécification complète : [docs/PROTOCOL.md](docs/PROTOCOL.md).

| Commande | Réponse | Erreurs | Implémenté | Test |
|---|---|---|:-:|---|
| *(connexion)* | `HELLO SOC-Collect v1` / `BUSY` | — | ✅ socle | R01, R07 |
| `ALERT <INFO\|WARN\|CRIT> <source> <message>` | `OK <id>` (séquentiel global, unique) ; ligne `ALERT id=… niveau=… source=… message=…` dans `soc.log` | `ERR 400 MISSING_ARG`, `BAD_LEVEL`, `BAD_SOURCE` | ✅ | P01–P04, P11, P12, T2, T7, M1 |
| `STATS` | `STATS total=<n> info=<n> warn=<n> crit=<n> actifs=<n>` | `ERR 400 TOO_MANY_ARGS` | ✅ | P05, P13, T2–T6 |
| `QUIT` | `BYE`, puis fermeture | `ERR 400 TOO_MANY_ARGS` | ✅ | P06 |
| `LAST <k>` (bonus, 1 ≤ k ≤ 10) | k dernières alertes `<id> <NIVEAU> <source> <message>`, puis `END` | `ERR 400 MISSING_ARG`, `TOO_MANY_ARGS`, `BAD_ARG` | ✅ | P00, P07, P08, P13 |
| commande inconnue | `ERR 400 UNKNOWN_CMD`, session maintenue | — | ✅ | P09, T3 |
| ligne trop longue | `ERR 413 LINE_TOO_LONG` | fermeture au 3e | ✅ socle | R05, R06 |
| inactivité 60 s | `ERR 408 TIMEOUT` | fermeture | ✅ socle | R11 |

## 4. Analyse de sécurité

*Coordination : Joseph. Chaque responsable rédige les menaces de son périmètre.*

Grille du sujet (3.1). Preuves de la version actuelle : `tests/socle_resultats.txt` (14 tests, 14 PASS, 0 FAIL, 0 SKIP, le 2026-12-08, Ubuntu 24.04, gcc 13.3.0) et `tests/sigpipe.txt`.

| Menace | Scénario de test | Contre-mesure | Exigence | Responsable | Preuve | Risque résiduel |
|---|---|---|---|---|---|---|
| Débordement de tampon | lignes de 1 000 et 100 000 octets | lecture bornée à 256 octets, `ERR 413`, resynchronisation | EX-06, EX-07 | Marwan | R05 : `ERR 413` puis la ligne suivante est traitée ; R14 : Valgrind 0 erreur | ligne sans fin envoyée lentement : place occupée jusqu'au délai |
| Entrée malformée | arguments manquants, en trop, vides, niveau ou source invalides, `k` non numérique / négatif / hors bornes, casse, octet de contrôle | analyse par `strcspn` (pas de `strtok`), `strtol` entièrement contrôlé (pas d'`atoi`), validation complète avant tout effet ; erreur `ERR 400 <MOTIF>` explicite | EX-11 | Samy | P02 (15 cas), P07 (11 cas `LAST`), P09 (11 cas), M1 (6 cas réseau) ; une alerte invalide ne modifie aucun compteur | aucun quota par source : une sonde valide peut émettre sans limite |
| Saturation des connexions | `max_clients + 2` connexions | `MAX_CLIENTS` atomique, `BUSY` sans thread ; limite par IP | EX-04 | Marwan | R07 : 5 threads pour 4 sessions, 2 `BUSY` sur 2, retour à 1 thread ; R08 | limite l'impact sans l'empêcher |
| Connexion muette | connexion sans envoi | `SO_RCVTIMEO` 60 s → `ERR 408` | EX-10 | Marwan | R11 : `ERR 408 TIMEOUT` après 60,1 s | délai par `recv()` : 1 octet toutes les 59 s garde la place |
| Condition de course | 8 threads × 1 000 `ALERT` + 2 lecteurs `STATS`/`LAST` ; T7 : 4 sondes simultanées | attribution de l'id, compteurs et historique dans une seule section critique (`verrou_etat`) | EX-13 | Samy | P12 : 8 000 ids distincts et consécutifs ; P13 : instantanés cohérents ; T7 : 100 ids distincts ; TSan 0 rapport ; sans le verrou : doublons et *data race* détectés | ThreadSanitizer ne voit que les entrelacements exécutés |
| Interblocage | appels croisés état / journal / places pendant la concurrence | ordre global `verrou_clients` → `verrou_etat` → `g_mutex`, et jamais deux verrous tenus en même temps | EX-14 | Samy | en-tête de `etat.h` ; lecture de code ; P12/P13 et T7 se terminent (aucun blocage) | règle à respecter par toute évolution future |
| Arrêt brutal (SIGPIPE) | client qui ferme pendant que le serveur écrit | `SIG_IGN` + `MSG_NOSIGNAL` | EX-09 | Marwan | R10 : `send errno=32` journalisé, serveur vivant ; contre-expérience : sans protection, le serveur **meurt** | aucun identifié |
| Fuites mémoire / descripteurs | T10 : 20 connexions sous Valgrind (8 normales, 4 maintenues + 2 `BUSY`, 2 fermées pour lignes trop longues, 1 octet nul, 1 muette, 2 Ctrl+C) | point de sortie unique `goto fin` ; journal fermé sans fuite | EX-12 | Joseph (T10), Marwan (code) | `tests/valgrind.txt` : 26 allocs / 26 frees, « All heap blocks were freed », 0 descripteur client ouvert, 0 erreur ; socle R12, R14 | à refaire sur la version complète (protocole réel) |
| Falsification du journal | envoi de `\r`, d'une fausse ligne datée, de ESC, DEL et d'octets UTF-8 | neutralisation `\xNN` avant écriture, `\` échappé | EX-15 | Joseph | J04 (unitaire) ; S2 (réseau) : 0 fausse ligne, 0 ligne non conforme dans `soc.log` | attaquant **local** : le fichier n'est ni signé ni chaîné |

**Justification SIGPIPE (EX-09)** — *Marwan* : les deux mécanismes sont utilisés. `sigaction(SIGPIPE, SIG_IGN)` protège tout le processus, y compris d'éventuels futurs appels d'écriture ; `MSG_NOSIGNAL` protège chaque `send()` même si un module réactivait le signal, et `SIG_IGN` couvre les systèmes où `MSG_NOSIGNAL` n'existe pas. La contre-expérience (`make sigpipe`) montre qu'une copie sans protection meurt sur le scénario de R10, alors que le serveur du dépôt journalise `send errno=32` et continue.

## 5. Questions

*Réponses de 5 à 10 lignes chacune, à rédiger par l'équipe à partir des résultats réels.* ✍️

**1. Pourquoi MAX_CLIENTS limite-t-il l'impact d'une saturation sans l'empêcher ? Que se passe-t-il pour les utilisateurs légitimes quand le serveur répond BUSY ?** — *rédacteur proposé : Marwan*

> À rédiger.

**2. Quelle information votre journal permet-il de reconstituer après un incident ? Qu'est-ce qui manque pour une investigation sérieuse ?** — *rédacteur proposé : Joseph*

> Le journal permet de reconstituer la chronologie de chaque session : heure de connexion (`CONNECT`), IP:port de la sonde, numéro de session qui relie toutes les lignes d'une même connexion, commandes refusées (`LINE_TOO_LONG`, `BAD_CHAR`), fin de session et sa cause (`QUIT`, fermeture, `timeout`, lignes trop longues), ainsi que les refus `BUSY` qui signalent une saturation. Avec le protocole, chaque alerte acceptée y figure avec son identifiant, son niveau, sa source et son message. Les lignes sont fiables dans leur forme : elles ne peuvent pas être entrelacées, et un client ne peut pas y injecter de fausse ligne (extrait : `tests/extrait_soc.log`).
>
> Il manque en revanche : une **intégrité** du fichier (signature ou chaînage par empreintes, sinon un attaquant local efface ses traces) ; un **horodatage de référence** (heure locale sans fuseau ni synchronisation NTP vérifiée, donc difficile à corréler avec d'autres équipements) ; une **identité** réelle des sondes (une IP n'est pas une preuve d'origine, pas d'authentification) ; une **centralisation** et une **rotation** (syslog/SIEM, conservation, sauvegarde hors de la machine) ; enfin le **contenu des sessions refusées** n'est pas conservé (on sait qu'une ligne était trop longue, pas ce qu'elle contenait), ce qui est voulu pour éviter de stocker une charge malveillante mais limite l'analyse.

**3. Citez deux faiblesses qui restent dans votre serveur et ce qu'il faudrait pour les corriger.** — *rédacteur proposé : Samy*

> **Aucune authentification ni chiffrement.** N'importe quel hôte qui atteint le port peut envoyer `ALERT CRIT …` : la source est un simple texte déclaré par le client, et le trafic circule en clair. Un attaquant peut noyer les analystes sous de fausses alertes ou en lire le contenu. Correction : TLS 1.3 avec certificat client par sonde (authentification mutuelle), ou à défaut un jeton par sonde vérifié côté serveur, plus une liste blanche d'adresses au pare-feu.
>
> **État uniquement en mémoire et limité.** Les compteurs, l'identifiant et l'historique `LAST` disparaissent à l'arrêt du serveur ; après un redémarrage, les identifiants recommencent à 1 et peuvent être confondus avec les anciens dans `soc.log`. De plus, la saturation reste possible (limite globale `MAX_CLIENTS`, limite par IP désactivée par défaut). Correction : persister l'état (fichier ou base, identifiant repris au démarrage) ou préfixer les identifiants par un numéro de démarrage ; activer `max_par_ip` et ajouter un quota d'alertes par source et par minute.

## 6. Mesures de capacité

*Rédacteur : Marwan* — mesuré le 2026-12-11 sur la **version complète** (protocole réel, `STATS`) avec `make capacite` → [tests/capacite.txt](tests/capacite.txt). Machine : conteneur Ubuntu 24.04 sous WSL2, 12 CPU, 7,4 Gio de RAM, pile par thread 8 Mio.

Procédure : pour chaque palier, le serveur est lancé avec `max_clients = N` ; `N − 1` sessions muettes occupent les places, la dernière mesure 50 allers-retours d'une commande ; on relève `ps -o nlwp=,rss=,vsz=` et on tente 2 connexions supplémentaires.

| max_clients | Sessions | Threads | RSS | VSZ | VSZ théorique (threads − 1) × pile | BUSY / 2 | Aller-retour moy. / max |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| 4 | 4 | 5 | 1,6 Mio | 34,7 Mio | 32 Mio | 2 / 2 | 0,139 / 0,192 ms |
| 50 | 50 | 51 | 2,2 Mio | 402,8 Mio | 400 Mio | 2 / 2 | 0,141 / 0,207 ms |
| 200 | 200 | 201 | 5,6 Mio | 1 603,4 Mio | 1 600 Mio | 2 / 2 | 0,149 / 0,240 ms |

> **Mesures (à relire par Marwan).** Au repos : RSS 1,5 Mio, VSZ 2,6 Mio. La VSZ suit exactement la théorie (≈ 8 Mio réservés par thread de session) : c'est de l'espace d'adressage, pas de la mémoire consommée. La RSS ne croît que d'environ 20 Kio par session (5,6 Mio à 200 sessions), car seules les pages de pile réellement touchées sont allouées. Le temps d'aller-retour de `STATS` reste stable (≈ 0,14 ms en moyenne, < 0,25 ms au maximum) de 4 à 200 sessions : le verrou de l'état n'est pas un goulet d'étranglement à cette échelle. Les 2 connexions au-delà de `max_clients` reçoivent `BUSY` à chaque palier. Limites : sessions majoritairement muettes (pas de charge d'écriture simultanée), machine unique ; au-delà de quelques milliers de sessions, l'espace d'adressage et la limite de threads du système deviendraient bloquants (modèle un thread par client).

## 7. Registre des risques

*Rédacteur : Joseph* — probabilité et impact de 1 à 4 ; criticité = P × I. Cotation sur l'hypothèse d'un déploiement sur le réseau interne d'un SOC.

| # | Risque | Probabilité (1-4) | Impact (1-4) | Criticité | Mesure proposée | Priorité |
|:-:|---|:-:|:-:|:-:|---|:-:|
| 1 | Fausses alertes injectées par un hôte non autorisé (aucune authentification des sondes) | 3 | 4 | 12 | TLS mutuel ou jeton par sonde ; liste blanche d'IP au pare-feu | 1 |
| 2 | Saturation volontaire ou accidentelle (`BUSY` pour les sondes légitimes, Slowloris lent) | 3 | 3 | 9 | activer la limite par IP ; échéance absolue par ligne ; supervision du taux de `BUSY` | 2 |
| 3 | Arrêt du serveur, point unique de défaillance : alertes perdues pendant l'arrêt | 2 | 4 | 8 | service supervisé (systemd `Restart=always`), sondes qui mettent en file et réessaient, second collecteur | 3 |
| 4 | Journal modifié ou effacé par un attaquant local ; disque plein | 2 | 3 | 6 | export vers syslog/SIEM, rotation, chaînage par empreintes ; alerte sur l'avertissement « ecriture fichier impossible » | 4 |
| 5 | Écoute ou modification des alertes sur le réseau (protocole en clair) | 2 | 3 | 6 | TLS 1.3 ; réseau d'administration dédié | 5 |
| 6 | Montée en charge : un thread par client (8 Mio de pile virtuelle chacun) | 2 | 2 | 4 | pool de threads + file bornée, ou `epoll` ; mesures `make capacite` sur la version complète | 6 |

---

## 8. Note de synthèse — à l'attention du DSI

*Rédacteur : Marwan, relue par Samy et Joseph* ✍️ — **une page maximum**, sans jargon inutile, chiffres réels uniquement.

**Objet** : déploiement interne du collecteur d'alertes SOC-Collect

**Contexte.** ✍️

**Choix d'architecture.** ✍️ (modèle, avantages, limites)

**Capacité mesurée.** ✍️ (tableau issu du §6)

**Risques opérationnels.** ✍️ (issus du §7)

**Recommandations.** ✍️ (avec niveau d'effort : faible / moyen / fort)

**Décision demandée.** ✍️ (déployer / déployer sous condition / ne pas déployer)
