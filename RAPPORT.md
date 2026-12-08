# RAPPORT — SOC-Collect

**Workshop « Serveur TCP multithread sécurisé en C » · ESGI Lyon · Bachelor 3 · 2026-2027**
**Enseignant** : F. TCHENAR · **Thème** : A — SOC-Collect
**Équipe** : Marwan (Team Leader, réseau & concurrence) · Samy (protocole & état partagé) · Joseph (sécurité & recette)

> [!IMPORTANT]
> **Document collaboratif en préparation.** Chaque section indique son rédacteur. Les sections marquées ✍️ sont **à rédiger** ; ne compléter qu'avec des résultats réellement obtenus sur la version testée, en citant le fichier de preuve.

| § | Section | Rédacteur | État |
|:-:|---|---|:-:|
| 1 | Contexte | Marwan | ✅ rédigé, à relire |
| 2 | Architecture | Marwan | ✅ partie réseau rédigée ; état métier et journal à compléter |
| 3 | Protocole implémenté | Samy | ✍️ |
| 4 | Analyse de sécurité (menaces + preuves) | Joseph (coordination), chacun pour son périmètre | 🟡 partie réseau rédigée |
| 5 | Réponses aux trois questions | équipe | ✍️ |
| 6 | Mesures de capacité | Marwan | ✍️ à mesurer sur la version complète |
| 7 | Registre des risques | Joseph | ✍️ |
| 8 | Note de synthèse DSI (une page) | Marwan, relue par tous | ✍️ |

> Le sujet prévoit un binôme ; l'équipe compte trois membres (organisation à faire valider par l'enseignant).

> **Déclaration d'utilisation d'outils d'assistance** — *à valider et compléter selon les règles de l'ESGI.* Proposition de rédaction (Marwan) : « Une première version complète du projet (code, tests, documentation) a été produite avec un assistant IA (Claude Code) et publiée depuis le compte de Marwan (PR #30, commit `04b9c28`). Elle a ensuite été retirée de la version courante : le socle réseau conservé, l'outillage et la documentation proviennent de cette assistance et sont repris par Marwan ; les modules de Samy et Joseph sont développés par eux. » Samy et Joseph complètent pour leur propre travail.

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

### 2.2 État partagé et mutex — *rédacteur : Samy* ✍️

> À rédiger : données partagées, verrou(s), ordre global des verrous (EX-14, en reprenant le commentaire de tête de `etat.h`), justification de l'absence de condition de course et d'interblocage.

### 2.3 Journalisation — *rédacteur : Joseph* ✍️

> À rédiger : format, mutex dédié, neutralisation, politique en cas d'échec d'écriture (EX-15).

## 3. Protocole implémenté

*Rédacteur : Samy* ✍️

> À compléter avec le protocole **final** réellement implémenté (sujet, partie 6, livrable 5). Garder `docs/PROTOCOL.md` cohérent.

| Commande | Réponse | Erreurs | Implémenté | Test |
|---|---|---|:-:|---|
| *(connexion)* | `HELLO SOC-Collect v1` / `BUSY` | — | ✅ socle | R01, R07 |
| `ALERT <niveau> <source> <message>` | | | | |
| `STATS` | | | | |
| `QUIT` | | | | |
| `LAST <k>` (bonus) | | | | |
| commande inconnue | | | | |
| ligne trop longue | `ERR 413 LINE_TOO_LONG` | fermeture au 3e | ✅ socle | R05, R06 |
| inactivité 60 s | `ERR 408 TIMEOUT` | fermeture | ✅ socle | R11 |

## 4. Analyse de sécurité

*Coordination : Joseph. Chaque responsable rédige les menaces de son périmètre.*

Grille du sujet (3.1). Preuves de la version actuelle : `tests/socle_resultats.txt` (14 tests, 14 PASS, 0 FAIL, 0 SKIP, le 2026-12-08, Ubuntu 24.04, gcc 13.3.0) et `tests/sigpipe.txt`.

| Menace | Scénario de test | Contre-mesure | Exigence | Responsable | Preuve | Risque résiduel |
|---|---|---|---|---|---|---|
| Débordement de tampon | lignes de 1 000 et 100 000 octets | lecture bornée à 256 octets, `ERR 413`, resynchronisation | EX-06, EX-07 | Marwan | R05 : `ERR 413` puis la ligne suivante est traitée ; R14 : Valgrind 0 erreur | ligne sans fin envoyée lentement : place occupée jusqu'au délai |
| Entrée malformée | ✍️ | ✍️ | EX-11 | Samy | ✍️ | ✍️ |
| Saturation des connexions | `max_clients + 2` connexions | `MAX_CLIENTS` atomique, `BUSY` sans thread ; limite par IP | EX-04 | Marwan | R07 : 5 threads pour 4 sessions, 2 `BUSY` sur 2, retour à 1 thread ; R08 | limite l'impact sans l'empêcher |
| Connexion muette | connexion sans envoi | `SO_RCVTIMEO` 60 s → `ERR 408` | EX-10 | Marwan | R11 : `ERR 408 TIMEOUT` après 60,1 s | délai par `recv()` : 1 octet toutes les 59 s garde la place |
| Condition de course | ✍️ (test T7) | ✍️ | EX-13 | Samy | ✍️ | ✍️ |
| Interblocage | ✍️ | ✍️ | EX-14 | Samy | ✍️ | ✍️ |
| Arrêt brutal (SIGPIPE) | client qui ferme pendant que le serveur écrit | `SIG_IGN` + `MSG_NOSIGNAL` | EX-09 | Marwan | R10 : `send errno=32` journalisé, serveur vivant ; contre-expérience : sans protection, le serveur **meurt** | aucun identifié |
| Fuites mémoire / descripteurs | ✍️ (test T10, 20 connexions) | point de sortie unique `goto fin` | EX-12 | Joseph (T10), Marwan (code) | socle : R14 Valgrind 16 allocs / 16 frees, 0 descripteur ouvert ; R12 ; **T10 à faire** | ✍️ |
| Falsification du journal | ✍️ | ✍️ | EX-15 | Joseph | ✍️ | ✍️ |

**Justification SIGPIPE (EX-09)** — *Marwan* : les deux mécanismes sont utilisés. `sigaction(SIGPIPE, SIG_IGN)` protège tout le processus, y compris d'éventuels futurs appels d'écriture ; `MSG_NOSIGNAL` protège chaque `send()` même si un module réactivait le signal, et `SIG_IGN` couvre les systèmes où `MSG_NOSIGNAL` n'existe pas. La contre-expérience (`make sigpipe`) montre qu'une copie sans protection meurt sur le scénario de R10, alors que le serveur du dépôt journalise `send errno=32` et continue.

## 5. Questions

*Réponses de 5 à 10 lignes chacune, à rédiger par l'équipe à partir des résultats réels.* ✍️

**1. Pourquoi MAX_CLIENTS limite-t-il l'impact d'une saturation sans l'empêcher ? Que se passe-t-il pour les utilisateurs légitimes quand le serveur répond BUSY ?** — *rédacteur proposé : Marwan*

> À rédiger.

**2. Quelle information votre journal permet-il de reconstituer après un incident ? Qu'est-ce qui manque pour une investigation sérieuse ?** — *rédacteur proposé : Joseph*

> À rédiger.

**3. Citez deux faiblesses qui restent dans votre serveur et ce qu'il faudrait pour les corriger.** — *rédacteur proposé : Samy*

> À rédiger.

## 6. Mesures de capacité

*Rédacteur : Marwan* ✍️ — à mesurer sur la **version complète** avec `make capacite` (`tests/capacite.sh` → `tests/capacite.txt`).

Procédure : pour chaque palier, le serveur est lancé avec `max_clients = N` ; `N − 1` sessions muettes occupent les places, la dernière mesure 50 allers-retours d'une commande ; on relève `ps -o nlwp=,rss=,vsz=` et on tente 2 connexions supplémentaires.

| max_clients | Sessions | Threads | RSS | VSZ | VSZ théorique (threads − 1) × pile | BUSY / 2 | Aller-retour moy. / max |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| 4 | | | | | | | |
| 50 | | | | | | | |
| 200 | | | | | | | |

> Interprétation à rédiger : comparaison VSZ / RSS avec la théorie (8 Mio de pile réservés par thread), limites réelles du modèle, palier 200 mesuré ou non et pourquoi.

## 7. Registre des risques

*Rédacteur : Joseph* ✍️ — au moins 5 risques ; probabilité et impact de 1 à 4 ; criticité = P × I.

| # | Risque | Probabilité (1-4) | Impact (1-4) | Criticité | Mesure proposée | Priorité |
|:-:|---|:-:|:-:|:-:|---|:-:|
| 1 | | | | | | |
| 2 | | | | | | |
| 3 | | | | | | |
| 4 | | | | | | |
| 5 | | | | | | |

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
