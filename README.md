<div align="center">

<img src="assets/banner.svg" alt="SOC-COLLECT — Secure Multithreaded TCP Server" width="100%"/>

# SOC-COLLECT

### Secure Multithreaded TCP Server — collecteur d'alertes de sécurité en C

**ESGI Lyon · Bachelor 3 · Algorithmie & Langage C avancé · 2026-2027**<br/>
Enseignant : **F. TCHENAR** · Thème **A — SOC-Collect**

<br/>

[![CI](https://github.com/C17-cyber/SOC-Collect/actions/workflows/ci.yml/badge.svg)](https://github.com/C17-cyber/SOC-Collect/actions/workflows/ci.yml)
![C](https://img.shields.io/badge/C-gnu17-ff1f3d?style=for-the-badge&logo=c&logoColor=white&labelColor=0b0c10)
![POSIX](https://img.shields.io/badge/POSIX-sockets%20%2B%20pthreads-ff1f3d?style=for-the-badge&logo=linux&logoColor=white&labelColor=0b0c10)
![TCP](https://img.shields.io/badge/TCP-IPv4%20%3A7000-ff1f3d?style=for-the-badge&logo=cloudflare&logoColor=white&labelColor=0b0c10)
<br/>
![GCC](https://img.shields.io/badge/gcc--Wall%20--Wextra%20--Werror-0b0c10?style=for-the-badge&logo=gnu&logoColor=ff1f3d)
![Valgrind](https://img.shields.io/badge/Valgrind-memcheck-0b0c10?style=for-the-badge&logo=linux&logoColor=ff1f3d)
![TSan](https://img.shields.io/badge/ThreadSanitizer-race%20detection-0b0c10?style=for-the-badge&logo=llvm&logoColor=ff1f3d)
![Docker](https://img.shields.io/badge/Docker-Ubuntu%2024.04-0b0c10?style=for-the-badge&logo=docker&logoColor=ff1f3d)

<br/>

<a href="#-démarrage-rapide"><b>Démarrage rapide</b></a> ·
<a href="docs/PROTOCOL.md"><b>Protocole</b></a> ·
<a href="docs/ARCHITECTURE.md"><b>Architecture</b></a> ·
<a href="docs/SECURITY.md"><b>Sécurité</b></a> ·
<a href="RAPPORT.md"><b>Rapport</b></a>

</div>

<img src="assets/divider.svg" width="100%" alt=""/>

> [!IMPORTANT]
> **Version complète intégrée.** `main` + la PR du protocole contiennent tous les modules réels : socle réseau (Marwan), protocole métier et état partagé (`protocole.c`, `etat.c` — périmètre de Samy, écrit avec assistance IA, voir [RAPPORT.md](RAPPORT.md)), journalisation, client et recette (Joseph). Les stubs temporaires ont été retirés. Voir [État d'avancement](#-état-davancement).

> [!NOTE]
> **Projet pédagogique.** SOC-Collect démontre la programmation réseau concurrente et sécurisée en C. Il **n'est pas prêt pour la production** : pas de TLS, pas d'authentification des sondes, pas d'intégrité cryptographique des alertes. Voir [Limites connues](#-limites-connues).

## Sommaire

<table>
<tr><td valign="top">

1. [Présentation](#-présentation)
2. [État d'avancement](#-état-davancement)
3. [Objectifs](#-objectifs)
4. [Équipe](#-équipe)
5. [Technologies](#-technologies)
6. [Fonctionnalités](#-fonctionnalités)
7. [Démo](#-démo)
8. [Architecture](#-architecture)

</td><td valign="top">

9. [Arborescence](#-arborescence)
10. [Démarrage rapide](#-démarrage-rapide)
11. [Client et mode fragmenté](#-client-et-mode-fragmenté)
12. [Protocole](#-protocole)
13. [Sécurité](#-mécanismes-de-sécurité)
14. [Tests et preuves](#-tests-et-preuves)

</td><td valign="top">

15. [Capacité](#-capacité)
16. [Documentation](#-documentation)
17. [Roadmap](#-roadmap)
18. [Workflow Git](#-workflow-git)
19. [Limites connues](#-limites-connues)

</td></tr>
</table>

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Présentation

Un **SOC** (*Security Operations Center*) reçoit en continu les alertes de dizaines de sondes : IDS, pare-feu, antivirus, EDR. **SOC-Collect** sera le point de collecte central. Cible du projet :

- il accepte les connexions TCP des sondes, **un thread par sonde** ;
- il **numérote** chaque alerte avec un identifiant global unique, même quand deux sondes émettent au même instant ;
- il **journalise** chaque alerte et chaque événement de session dans `soc.log`, en neutralisant les tentatives de falsification ;
- il fournit aux analystes des **statistiques en temps réel** (`STATS`) et les **dernières alertes** (`LAST`) ;
- il **résiste** aux entrées malformées, aux lignes géantes, à la saturation, aux connexions muettes et aux déconnexions brutales.

## ▌ État d'avancement

| Brique | Responsable | État | Où |
|---|---|:-:|---|
| 🛰️ **Socle réseau** : socket, threads, `MAX_CLIENTS` / `BUSY`, flux TCP, `ERR 413`, SIGPIPE, inactivité, arrêt propre, limite par IP | Marwan | ✅ **Disponible** | `serveur.c`, `net_util.*`, `commun.h` |
| 🧩 **Interfaces communes** : `traiter_commande`, `journaliser`, `serveur_clients_actifs` | Équipe | ✅ Fixées | `protocole.h`, `journal.h`, `commun.h` |
| 📡 **Protocole métier** : `ALERT`, `STATS`, `QUIT`, état partagé, mutex, `LAST` (bonus) | Samy | 🔍 **En revue** (PR feature/samy-protocol) | `protocole.c`, `etat.c/.h`, `tests/test_protocole.c` |
| 🛡️ **Journalisation thread-safe** et **client** interactif / fragmenté | Joseph | ✅ **Disponible** (PR #32) | `journal.c`, `client.c`, `tests/test_journal.c` |
| 🧪 **Recette officielle** T1..T10, Valgrind, TSan | Joseph | ✅ **Complète** (T1..T10, S1..S4, M1, C1..C4) | `tests/scenario.sh` |
| 📊 **Mesures de capacité** sur la version complète | Marwan | ✅ Mesurées ([tests/capacite.txt](tests/capacite.txt)) | `tests/capacite.sh` |
| 📝 **Rapport final** et note DSI | Équipe | ✍️ **En préparation** | [RAPPORT.md](RAPPORT.md) |

> [!WARNING]
> Une première version complète, produite avec un outil d'assistance IA puis publiée depuis le compte de Marwan (PR #30), a été **retirée de la version courante** pour que chaque membre développe réellement son module. Elle reste visible dans l'historique Git public (commit `04b9c28`). Les résultats de cette version (recette 32/32, 39 tests unitaires, bonus métier) **ne s'appliquent pas** à la version actuelle.

## ▌ Objectifs

| # | Objectif du workshop | Où le voir |
|:-:|---|---|
| 1 | Serveur TCP concurrent, un thread par client, limite `MAX_CLIENTS`, refus explicite `BUSY` | `serveur.c`, test R07 |
| 2 | État partagé protégé par `pthread_mutex_t`, sans condition de course ni interblocage | `etat.c`, `etat.h` (Samy), tests P12, P13, T7 |
| 3 | TCP traité comme un flux : lignes délimitées par `\n`, lecture bornée, envoi complet | `net_util.c`, tests R04, R05 |
| 4 | Éprouver le serveur comme un attaquant | `tests/scenario.sh` (Joseph) |
| 5 | Défendre l'architecture devant un décideur | [RAPPORT.md](RAPPORT.md), note DSI |

## ▌ Équipe

<table>
<tr>
<th align="center">Marwan</th>
<th align="center">Samy</th>
<th align="center">Joseph</th>
</tr>
<tr>
<td align="center"><b>Team Leader</b><br/>Lead Developer &amp; Network Architect</td>
<td align="center"><b>Backend Developer</b><br/>SOC Protocol Engineer</td>
<td align="center"><b>Security Engineer</b><br/>QA Engineer</td>
</tr>
<tr>
<td><code>serveur.c</code> · <code>net_util.*</code> · <code>commun.h</code> · <code>Makefile</code> · CI · capacité</td>
<td><code>protocole.c</code> · <code>etat.*</code> · tests unitaires · <code>LAST</code></td>
<td><code>journal.c</code> · <code>client.c</code> · recette · Valgrind · TSan</td>
</tr>
<tr>
<td align="center">✅ socle disponible</td>
<td align="center">🔍 protocole, état, tests (en revue)</td>
<td align="center">✅ journal, client, recette</td>
</tr>
<tr>
<td><code>feature/marwan-network</code></td>
<td><code>feature/samy-protocol</code></td>
<td><code>feature/joseph-security</code></td>
</tr>
</table>

> [!NOTE]
> Le sujet est prévu **en binôme** ; l'équipe compte **trois** membres. Cette organisation doit être validée par l'enseignant. Missions détaillées : [docs/RESPONSABILITES.md](docs/RESPONSABILITES.md).

## ▌ Technologies

| Domaine | Choix |
|---|---|
| Langage | C (gnu17), `gcc -Wall -Wextra -Werror -g -pthread`, **zéro avertissement** |
| Réseau | sockets POSIX, TCP/IPv4, `SO_REUSEADDR`, `SO_RCVTIMEO`, `SO_SNDTIMEO`, `MSG_NOSIGNAL` |
| Concurrence | `pthread_create`, `pthread_detach`, `pthread_mutex_t`, `pthread_cond_t`, `pthread_sigmask` |
| Qualité | Valgrind (memcheck + `--track-fds`), ThreadSanitizer, AddressSanitizer + UBSan |
| Recette | Bash + `nc` (netcat-openbsd), client C, `ps`, `/proc` |
| Outillage | GNU Make, GitHub Actions, Docker (Ubuntu 24.04) |

## ▌ Fonctionnalités

<table>
<tr><td width="50%" valign="top">

**Socle réseau — disponible (Marwan)**

- ✅ Port et capacité configurables, `strtol` contrôlé (EX-01)
- ✅ `SO_REUSEADDR`, `bind`, `listen(16)`, retours testés (EX-02)
- ✅ Un thread détaché par client, contexte sur le tas (EX-03)
- ✅ `MAX_CLIENTS` atomique (check-then-act) + `BUSY` sans thread (EX-04)
- ✅ Bannière `HELLO SOC-Collect v1` (EX-05)
- ✅ Reconstitution des lignes fragmentées ou groupées (EX-06)
- ✅ `ERR 413` + resynchronisation, fermeture au 3e (EX-07)
- ✅ Envoi complet, protection SIGPIPE (EX-08, EX-09)
- ✅ Inactivité 60 s → `ERR 408 TIMEOUT` (EX-10)
- ✅ Point de sortie unique par session (EX-12)
- ⭐ Arrêt propre sur `SIGINT` / `SIGTERM` (bonus)
- ⭐ Limite de connexions par adresse IP (bonus)

</td><td width="50%" valign="top">

**Modules métier**

- ✅ `ALERT`, `STATS`, `QUIT`, identifiants uniques, compteurs — **Samy**
- ✅ État partagé, mutex métier, ordre des verrous (EX-13, EX-14) — **Samy**
- ✅ Analyse stricte des arguments (EX-11) — **Samy**
- ⭐ `LAST <k>` (bonus) — **Samy**
- ✅ Journal thread-safe, neutralisé, `soc.log` (EX-15) — **Joseph**
- ✅ Client interactif + mode `-frag <n>` (EX-16, EX-17) — **Joseph**
- ✅ Recette T1..T10, Valgrind, TSan — **Joseph**

**Outillage en place**

- 🧪 Tests du socle réseau R01..R14 (`make test-socle`)
- 🧪 Tests unitaires métier P00..P13 (`make unit`, `unit-tsan`, `unit-asan`)
- 🐳 Environnement Docker identique à la CI

</td></tr>
</table>

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Démo

<div align="center">
<img src="assets/terminal.svg" alt="Session SOC-Collect animée" width="92%"/>
<br/><sub>Illustration animée du <b>protocole cible</b> : les commandes métier ne sont pas encore implémentées dans la version actuelle (voir <a href="#-protocole">Protocole</a> pour une session réelle du socle).</sub>
</div>

## ▌ Architecture

<div align="center">
<img src="assets/flux.svg" alt="Flux : sondes, accept(), threads, état partagé, journal" width="100%"/>
</div>

<details open>
<summary><b>Vue des modules</b></summary>

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#14060a','primaryTextColor':'#ffffff','primaryBorderColor':'#ff1f3d','lineColor':'#ff1f3d','secondaryColor':'#1b1c22','tertiaryColor':'#0b0c10','edgeLabelBackground':'#1b1c22','fontFamily':'monospace'}}}%%
flowchart LR
    subgraph Sondes
        IDS[IDS] & FW[Pare-feu] & AV[Antivirus]
    end
    subgraph Processus serveur
        MAIN["main / accept<br/>check-then-act"]
        T1[gerer_client #1] & T2[gerer_client #2] & T3[gerer_client #n]
        PROTO["protocole.c (Samy)<br/>traiter_commande"]
        NET[net_util.c<br/>lire_ligne / envoyer_tout]
    end
    subgraph Ressources partagées
        CL[("verrou_clients<br/>serveur.c")]
        ET[("état métier (Samy)")]
        JO[("journal.c (Joseph)<br/>soc.log")]
    end
    IDS & FW & AV -->|TCP :7000| MAIN
    MAIN -->|pthread_create + detach| T1 & T2 & T3
    MAIN --> CL
    T1 & T2 & T3 -.->|fin de session| CL
    T1 & T2 & T3 --> NET
    T1 & T2 & T3 --> PROTO
    PROTO --> ET & JO
```

Tous les nœuds sont des modules réels ; les stubs du développement progressif ont été retirés.
</details>

<details>
<summary><b>Cycle de vie d'une connexion</b></summary>

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#14060a','primaryTextColor':'#ffffff','primaryBorderColor':'#ff1f3d','lineColor':'#ff1f3d','fontFamily':'monospace'}}}%%
stateDiagram-v2
    [*] --> Acceptee: accept()
    Acceptee --> Refusee: plein / limite IP
    Refusee --> [*]: BUSY, close, journal (aucun thread)
    Acceptee --> Session: malloc ctx + pthread_create + detach
    Session --> Session: ligne -> traiter_commande -> envoyer_tout
    Session --> Session: ERR 413 (1er, 2e)
    Session --> Fin: QUIT, EOF, 3e ERR 413, TIMEOUT 60 s, erreur
    Fin --> [*]: close, DISCONNECT, free, place rendue
```
</details>

<details>
<summary><b>Séquence client-serveur</b></summary>

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#14060a','primaryTextColor':'#ffffff','primaryBorderColor':'#ff1f3d','lineColor':'#ff1f3d','actorBkg':'#14060a','actorTextColor':'#ffffff','actorBorder':'#ff1f3d','signalColor':'#ff1f3d','signalTextColor':'#ff1f3d','noteBkgColor':'#1b1c22','noteTextColor':'#ffffff','fontFamily':'monospace'}}}%%
sequenceDiagram
    autonumber
    participant S as Sonde
    participant P as Thread principal
    participant T as gerer_client
    participant E as etat.c (Samy)
    participant J as journal.c (Joseph)
    S->>P: connect()
    P->>P: reserver_place() [verrou_clients]
    P->>T: pthread_create + detach
    T->>S: HELLO SOC-Collect v1
    S->>T: ALERT CRIT edr-07 Ransomware
    T->>E: enregistrer_alerte() [verrou_etat] -> id 1
    T->>J: [CRIT] ALERT id=1 [verrou_journal]
    T->>S: OK 1
    S->>T: QUIT
    T->>S: BYE
    T->>P: liberer_place() [verrou_clients]
```
<sub>Séquence implémentée (version complète).</sub>
</details>

<details>
<summary><b>Synchronisation des ressources</b></summary>

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#14060a','primaryTextColor':'#ffffff','primaryBorderColor':'#ff1f3d','lineColor':'#ff1f3d','fontFamily':'monospace'}}}%%
flowchart TB
    R["Règle du socle : verrou_clients n'est jamais tenu<br/>pendant un appel bloquant ni un autre module"]
    A["verrou_clients (serveur.c) ✅<br/>nb_clients · table IP · cond_sessions"] -.->|ordre global documenté dans etat.h| B["verrou_etat (etat.c, Samy) ✅<br/>id · compteurs · historique LAST"] -.-> C["g_mutex, verrou du journal (Joseph) ✅<br/>toujours le dernier verrou"]
    R -.-> A
```

| Mutex | Protège | Responsable | État |
|---|---|---|:-:|
| `verrou_clients` | `nb_clients`, table par IP, attente de fin des sessions | Marwan | ✅ |
| `verrou_etat` | identifiants, compteurs, historique `LAST` | Samy | ✅ |
| `g_mutex` (journal) | écriture de `soc.log` + stderr, compteur d'échecs | Joseph | ✅ |

</details>

## ▌ Arborescence

```text
SOC-Collect/
├── serveur.c            main, accept, gerer_client, places, signaux  (Marwan) ✅
├── net_util.c/.h        lire_ligne, envoyer_tout, repondre           (Marwan) ✅
├── commun.h             constantes, contexte_client_t                (Marwan) ✅
├── protocole.h          contrat traiter_commande                     (interface)
├── etat.h               interface de l'état + ordre des verrous      (Samy)   ✅
├── journal.h            contrat journaliser                          (interface)
├── protocole.c · etat.c commandes métier, état partagé sous mutex   (Samy)   ✅
├── journal.c · client.c                                              (Joseph) ✅
├── Makefile             all complet clean tsan asan test-socle unit test ...  (Marwan)
├── RAPPORT.md           rapport collaboratif                         (équipe)
├── tests/
│   ├── socle_reseau.sh  tests du socle réseau R01..R14               (Marwan) ✅
│   ├── client_epipe.pl  client de test qui provoque EPIPE (R10)      (Marwan)
│   ├── capacite.sh · contre_experience_sigpipe.sh                    (Marwan)
│   ├── socle_resultats.txt · sigpipe.txt   preuves de la version actuelle
│   └── scenario.sh · test_journal.c · test_protocole.c               (Joseph · Samy) ✅
├── docs/                ARCHITECTURE PROTOCOL SECURITY CONTRIBUTING ROADMAP
│                        RESPONSABILITES INTEGRATION GITHUB_SETUP CONFORMITE
├── assets/              SVG animés du README (+ generer_svg.py)
├── docker/Dockerfile    environnement Linux de recette
└── .github/             CI, modèles d'issues et de pull request
```

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Démarrage rapide

**Prérequis** : Linux, WSL ou macOS, `gcc`, `make`, `nc` (netcat-openbsd), `perl` ; pour les tests : `valgrind`, `procps`.

```bash
# Ubuntu / WSL
sudo apt install build-essential valgrind netcat-openbsd procps

git clone https://github.com/C17-cyber/SOC-Collect.git
cd SOC-Collect
make                 # ./serveur et ./client, zéro avertissement
make test-socle      # tests du socle réseau R01..R14
./serveur            # port 7000, 4 clients
```

<details>
<summary><b>Sous Windows sans WSL : Docker</b></summary>

```bash
docker build -t soc-collect-dev docker
docker run --rm -it -v "$PWD":/src -w /src soc-collect-dev bash
# pour ThreadSanitizer :
docker run --rm -it --security-opt seccomp=unconfined -v "$PWD":/src -w /src soc-collect-dev bash
```
</details>

**Lancement du serveur**

```bash
./serveur [port] [max_clients] [max_par_ip]
./serveur 7000 4          # valeurs par défaut du sujet
./serveur 7000 50 5       # 50 clients, 5 par adresse IP (bonus)
# Ctrl+C : arrêt propre (plus d'accept, attente des sessions)
```

**Cibles Make**

| Cible | Effet | Disponible |
|---|---|:-:|
| `make` / `make all` | `./serveur` et `./client` | ✅ |
| `make complet` | version finale : vérifie la présence de tous les modules réels | ✅ |
| `make clean` | supprime binaires et objets | ✅ |
| `make tsan` / `make asan` | `./serveur_tsan` / `./serveur_asan` | ✅ |
| `make test-socle` | tests du socle R01..R14 → `tests/socle_resultats.txt` | ✅ |
| `make test-socle-rapide` | idem sans l'attente de 60 s | ✅ |
| `make sigpipe` | contre-expérience EX-09 → `tests/sigpipe.txt` | ✅ |
| `make capacite` | mesures 4 / 50 / 200 clients → `tests/capacite.txt` | ✅ |
| `make unit` / `unit-tsan` / `unit-asan` | tests unitaires métier P00..P13 (+ Valgrind, TSan, ASan/UBSan) | ✅ |
| `make test` | recette officielle T1..T10 (`tests/scenario.sh`, Joseph) → `tests/resultats.txt` | ✅ |
| `make help` | liste des cibles | ✅ |

Intégration des modules : [docs/INTEGRATION.md](docs/INTEGRATION.md).

## ▌ Client et mode fragmenté

```bash
./client 127.0.0.1 7000             # interactif : une commande par ligne
./client 127.0.0.1 7000 -frag 2     # chaque ligne envoyée par morceaux de 2 octets, 100 ms entre deux
```

> [!NOTE]
> `client.c` est **à développer par Joseph** (EX-16, EX-17) ; l'usage ci-dessus est celui imposé par le sujet. En attendant, utiliser `nc 127.0.0.1 7000`.

## ▌ Protocole

Protocole **cible** du thème A. Colonne « État » : ce que fait la version actuelle.

| Commande | Réponse | Erreurs | État |
|---|---|---|:-:|
| *(connexion)* | `HELLO SOC-Collect v1` | `BUSY` puis fermeture | ✅ socle |
| `ALERT <INFO\|WARN\|CRIT> <source> <message>` | `OK <id>` | `ERR 400 MISSING_ARG` / `BAD_LEVEL` / `BAD_SOURCE` | ✅ Samy |
| `STATS` | `STATS total=<n> info=<n> warn=<n> crit=<n> actifs=<n>` | `ERR 400 TOO_MANY_ARGS` | ✅ Samy |
| `QUIT` | `BYE` puis fermeture | `ERR 400 TOO_MANY_ARGS` | ✅ Samy |
| `LAST <k>` ⭐ (1..10) | `<id> <NIVEAU> <source> <message>` par alerte, puis `END` | `ERR 400 MISSING_ARG` / `TOO_MANY_ARGS` / `BAD_ARG` | ✅ Samy |
| *(autre)* | — | `ERR 400 UNKNOWN_CMD` (session maintenue) | ✅ Samy |
| *(ligne > 255 octets)* | — | `ERR 413 LINE_TOO_LONG` (fermeture au 3e) | ✅ socle |
| *(octet nul dans la ligne)* | — | `ERR 400 BAD_CHAR` | ✅ socle |
| *(60 s sans rien)* | — | `ERR 408 TIMEOUT` puis fermeture | ✅ socle |

Spécification complète (règles de source, de message, de `k`, journal) : [docs/PROTOCOL.md](docs/PROTOCOL.md).

<details>
<summary><b>Session réelle avec la version complète</b></summary>

```console
$ printf 'ALERT WARN ids-01 Scan de ports\nALERT CRIT fw-02 Connexion SSH suspecte\nALERT FOO ids-01 x\nSTATS\nLAST 2\nQUIT\n' | nc -N 127.0.0.1 7000
HELLO SOC-Collect v1
OK 1
OK 2
ERR 400 BAD_LEVEL
STATS total=2 info=0 warn=1 crit=1 actifs=1
1 WARN ids-01 Scan de ports
2 CRIT fw-02 Connexion SSH suspecte
END
BYE
```

Lignes correspondantes de `soc.log` :

```text
2026-12-11T13:34:53 [INFO] s=1 127.0.0.1:43940 CONNECT
2026-12-11T13:34:53 [WARN] s=1 127.0.0.1:43940 ALERT id=1 niveau=WARN source=ids-01 message=Scan de ports
2026-12-11T13:34:53 [CRIT] s=1 127.0.0.1:43940 ALERT id=2 niveau=CRIT source=fw-02 message=Connexion SSH suspecte
2026-12-11T13:34:53 [WARN] s=1 127.0.0.1:43940 PROTO ERR 400 BAD_LEVEL
2026-12-11T13:34:53 [INFO] s=1 127.0.0.1:43940 DISCONNECT cause=QUIT
```
</details>

<details>
<summary><b>Saturation : le 5e client reçoit BUSY</b></summary>

```console
$ ./serveur 7000 4 &
$ for i in 1 2 3 4 5; do sleep 5 | nc -N 127.0.0.1 7000 & sleep 0.2; done
HELLO SOC-Collect v1   (x4)
BUSY                   (5e connexion, fermée sans créer de thread)
$ ps -o nlwp= -p $(pgrep -x serveur)
5                      (1 thread principal + 4 sessions)
```
</details>

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Mécanismes de sécurité

| Menace | Contre-mesure | Exigence | Responsable | Preuve (version actuelle) |
|---|---|---|---|---|
| 💥 Débordement de tampon | lecture bornée à `MAX_LIGNE`, `ERR 413`, resynchronisation | EX-06, EX-07 | Marwan | R05, R06, R14 (Valgrind), ASan |
| 🌊 Saturation | `MAX_CLIENTS` + `BUSY`, aucun thread au-delà ; limite par IP | EX-04 | Marwan | R07, R08 |
| 🐌 Connexion muette | `SO_RCVTIMEO` 60 s → `ERR 408` | EX-10 | Marwan | R11 |
| ☠️ SIGPIPE | `SIG_IGN` + `MSG_NOSIGNAL` | EX-09 | Marwan | R10 + contre-expérience |
| 🕳️ Fuites | point de sortie unique `goto fin` | EX-12 | Marwan | R09, R12, R14 |
| 🧨 Entrée malformée | analyse stricte (`strcspn`, `strtol` contrôlé), validation avant tout effet | EX-11 | Samy | P02, P07, P09, M1 |
| 🏁 Condition de course | id + compteurs + historique dans une section critique | EX-13 | Samy | P12, P13, T7, TSan |
| 🔒 Interblocage | ordre global documenté dans `etat.h`, jamais deux verrous tenus | EX-14 | Samy | lecture de code, P12/P13 |
| 🖋️ Falsification du journal | neutralisation avant écriture | EX-15 | Joseph | J04, S2 |

> [!TIP]
> La contre-expérience `make sigpipe` compile une copie du serveur **sans** protection SIGPIPE et rejoue le test R10 : la copie **meurt**, le serveur du dépôt journalise `send errno=32` et continue. Résultat de la version actuelle : [tests/sigpipe.txt](tests/sigpipe.txt).

## ▌ Tests et preuves

Tests du **socle réseau** (`tests/socle_reseau.sh`, Marwan) sur la version actuelle, exécutés **localement** (conteneur Ubuntu 24.04, gcc 13.3.0, Valgrind 3.22.0) **et dans GitHub Actions** (runner `ubuntu-24.04`, PR #31, 3 jobs verts) :

| Campagne | Résultat | Fichier |
|---|---|---|
| `make` (`-Wall -Wextra -Werror`) | **0 avertissement** | — |
| `make test-socle` (R01–R14, local + CI) | **14 tests · 14 PASS · 0 FAIL · 0 SKIP** | [tests/socle_resultats.txt](tests/socle_resultats.txt) |
| Socle sous ThreadSanitizer (local + CI) | **0 rapport** · 12 PASS · 2 SKIP (R11, R14 non exécutés sous sanitizer) | job CI `ThreadSanitizer` |
| Socle sous ASan + UBSan (local + CI) | **0 rapport** · 12 PASS · 2 SKIP (R11, R14 non exécutés sous sanitizer) | job CI `AddressSanitizer + UBSan` |
| Contre-expérience SIGPIPE | sans protection : serveur **mort** ; avec : vivant | [tests/sigpipe.txt](tests/sigpipe.txt) |
| Tests unitaires métier (`make unit`) | ⏳ **non applicable** : à écrire par Samy | — |
| Recette officielle T1..T10 (`make test`) | ⏳ **non applicable** : à écrire par Joseph | — |

<details>
<summary><b>Détail des tests du socle</b></summary>

| Test | Vérifie | Exigence |
|---|---|---|
| R01 | bannière `HELLO SOC-Collect v1` | EX-05 |
| R02 | arguments invalides du serveur → code 1 | EX-01 |
| R03 | une réponse par ligne via `traiter_commande` | contrat |
| R04 | ligne coupée en 2, 3 lignes groupées, ligne en 4 morceaux | EX-06 |
| R05 | 1 000 et 100 000 octets → `ERR 413`, ligne suivante traitée | EX-07 |
| R06 | 3e dépassement → fermeture | EX-07 |
| R07 | 4 sessions = 5 threads, exactement 2 `BUSY`, retour à 1 thread | EX-03, EX-04 |
| R08 | limite par IP → `BUSY` | bonus |
| R09 | client tué (Ctrl+C) → serveur vivant, `DISCONNECT` | EX-12 |
| R10 | `send()` en `EPIPE` journalisé, serveur vivant | EX-09 |
| R11 | `ERR 408 TIMEOUT` après ~60 s | EX-10 |
| R12 | au repos : 1 descripteur (écoute), threads au niveau de référence | EX-12 |
| R13 | `SIGINT` → code 0, `STOP` journalisé | bonus |
| R14 | Valgrind : 0 fuite, 0 erreur, 0 descripteur ouvert | EX-12 |

Ces tests ne remplacent pas la recette officielle T1..T10, qui reste à écrire par Joseph.
</details>

> [!WARNING]
> ThreadSanitizer ne voit que les entrelacements réellement exécutés : zéro rapport est un indice fort, **pas une preuve**. Sur les noyaux récents (`vm.mmap_rnd_bits=32`), le TSan de GCC 13 exige `setarch -R` localement (variable `PREFIXE_SERVEUR`) ; la CI règle `vm.mmap_rnd_bits=28`.

## ▌ Capacité

Les mesures 4 / 50 / 200 clients (threads, RSS, VSZ, refus `BUSY`, temps de réponse) seront **refaites sur la version complète** avec `make capacite` (Marwan, ticket #18) et analysées dans [RAPPORT.md](RAPPORT.md#6-mesures-de-capacité). Théorie du cours : chaque thread **réserve** 8 Mio de pile virtuelle (`ulimit -s`), mais seules les pages réellement touchées occupent de la mémoire physique.

## ▌ Documentation

| Document | Contenu |
|---|---|
| [RAPPORT.md](RAPPORT.md) | rapport collaboratif : sections à compléter par chaque membre, **note DSI** |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | modules, structures, cycle de vie, synchronisation, erreurs, signaux |
| [docs/PROTOCOL.md](docs/PROTOCOL.md) | spécification du protocole, erreurs, limites exactes |
| [docs/SECURITY.md](docs/SECURITY.md) | modèle de menace, contre-mesures, risques résiduels |
| [docs/CONFORMITE.md](docs/CONFORMITE.md) | matrice EX-01..EX-17 et T1..T10 → fichier, responsable, test, preuve |
| [docs/RESPONSABILITES.md](docs/RESPONSABILITES.md) | fiches de mission de Marwan, Samy, Joseph |
| [docs/INTEGRATION.md](docs/INTEGRATION.md) | intégration des modules réels, retrait des stubs, version complète |
| [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) | branches, commits, PR, relecture |
| [docs/GITHUB_SETUP.md](docs/GITHUB_SETUP.md) | permissions, protection, labels, jalons, tickets |
| [docs/ROADMAP.md](docs/ROADMAP.md) | jalons J0–J5 et checkpoints C0–C5 |

## ▌ Roadmap

| Jalon | Contenu | État |
|---|---|:-:|
| J0 Lancement | dépôt, Makefile, en-têtes, contrat d'interface | ✅ |
| J1 Socle réseau | socket, bannière, `lire_ligne`, `envoyer_tout` · client (Joseph) | ✅ |
| J2 Concurrence | threads, `MAX_CLIENTS`, sortie unique · journal, état (Samy, Joseph) | ✅ |
| J3 Protocole métier | ALERT, STATS, QUIT (Samy) · intégration dans `gerer_client` | 🔍 en revue |
| J4 Durcissement & recette | 413, SIGPIPE, timeout ✅ · recette, Valgrind, TSan (Joseph) ✅ · relecture croisée | 🟡 relecture |
| J5 Synthèse SI | mesures, risques, note DSI | ✍️ |

Détail et suites possibles : [docs/ROADMAP.md](docs/ROADMAP.md).

## ▌ Workflow Git

```mermaid
%%{init: {'theme':'base','gitGraph
    commit id: "init"
    commit id: "v. complète (PR #30)"
    commit id: "socle collaboratif" type: HIGHLIGHT
    branch feature/samy-protocol
    branch feature/joseph-security
    checkout feature/samy-protocol
    commit id: "etat + mutex"
    commit id: "ALERT STATS QUIT"
    checkout feature/joseph-security
    commit id: "journal"
    commit id: "client -frag"
    commit id: "scenario.sh"
    checkout main
    merge feature/samy-protocol id: "PR Samy"
    merge feature/joseph-security id: "PR Joseph"
    commit id: "v1.0.0" type: HIGHLIGHT
```

`main` est protégée : tout passe par une **Pull Request** relue (1 approbation, conversations résolues) et validée par la CI. Chaque membre publie **son propre** travail, depuis sa branche, avec son propre compte. Règles : [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md).

## ▌ Limites connues

> [!CAUTION]
> - **Pas de TLS** : alertes lisibles et modifiables sur le réseau.
> - **Pas d'authentification des sondes** : n'importe quel hôte peut émettre des alertes.
> - **Pas d'intégrité cryptographique** du journal ni des alertes.
> - **`SO_RCVTIMEO` est un délai par `recv()`** : un client qui envoie 1 octet toutes les 59 s n'est jamais déconnecté (Slowloris lent).
> - **Un thread par client** : 8 Mio de mémoire virtuelle par session ; au-delà de quelques centaines de sondes, préférer un pool de threads ou `epoll`.
> - **État en mémoire** : compteurs et `LAST` sont perdus au redémarrage (le journal persiste).
> - **Limite par IP désactivée par défaut** (3e argument).
> - **Version actuelle incomplète** : sans les modules de Samy et Joseph, le serveur n'enregistre aucune alerte et n'écrit pas `soc.log`.

<img src="assets/divider.svg" width="100%" alt=""/>

<div align="center">
<sub>
SOC-Collect · ESGI Lyon · Bachelor 3 · 2026-2027 · Marwan · Samy · Joseph<br/>
Licence : aucune licence n'a encore été choisie par l'équipe.
</sub>
</div>
