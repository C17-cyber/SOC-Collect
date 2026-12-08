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
> **Projet pédagogique.** SOC-Collect démontre la programmation réseau concurrente et sécurisée en C. Il **n'est pas prêt pour la production** : pas de TLS, pas d'authentification des sondes, pas d'intégrité cryptographique des alertes. Voir [Limites connues](#-limites-connues).

## Sommaire

<table>
<tr><td valign="top">

1. [Présentation](#-présentation)
2. [Objectifs](#-objectifs)
3. [Équipe](#-équipe)
4. [Technologies](#-technologies)
5. [Fonctionnalités](#-fonctionnalités)
6. [Démo](#-démo)
7. [Architecture](#-architecture)

</td><td valign="top">

8. [Arborescence](#-arborescence)
9. [Démarrage rapide](#-démarrage-rapide)
10. [Client et mode fragmenté](#-client-et-mode-fragmenté)
11. [Protocole](#-protocole)
12. [Sécurité](#-mécanismes-de-sécurité)
13. [Tests et preuves](#-tests-et-preuves)

</td><td valign="top">

14. [Capacité mesurée](#-capacité-mesurée)
15. [Documentation](#-documentation)
16. [Roadmap](#-roadmap)
17. [Workflow Git](#-workflow-git)
18. [Limites connues](#-limites-connues)

</td></tr>
</table>

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Présentation

Un **SOC** (*Security Operations Center*) reçoit en continu les alertes de dizaines de sondes : IDS, pare-feu, antivirus, EDR. **SOC-Collect** est le point de collecte central :

- il accepte les connexions TCP des sondes, **un thread par sonde** ;
- il **numérote** chaque alerte avec un identifiant global unique, même quand deux sondes émettent au même instant ;
- il **journalise** chaque alerte et chaque événement de session dans `soc.log`, en neutralisant les tentatives de falsification ;
- il fournit aux analystes des **statistiques en temps réel** (`STATS`) et les **dernières alertes** (`LAST`) ;
- il **résiste** aux entrées malformées, aux lignes géantes, à la saturation, aux connexions muettes et aux déconnexions brutales.

## ▌ Objectifs

| # | Objectif du workshop | Où le voir |
|:-:|---|---|
| 1 | Serveur TCP concurrent, un thread par client, limite `MAX_CLIENTS`, refus explicite `BUSY` | `serveur.c`, test T6 |
| 2 | État partagé protégé par `pthread_mutex_t`, sans condition de course ni interblocage | `etat.c`, `etat.h`, T7, TSan |
| 3 | TCP traité comme un flux : lignes délimitées par `\n`, lecture bornée, envoi complet | `net_util.c`, T4, T5 |
| 4 | Éprouver le serveur comme un attaquant | `tests/scenario.sh` (32 tests) |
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
<td><code>protocole.*</code> · <code>etat.*</code> · tests unitaires · <code>LAST</code></td>
<td><code>journal.*</code> · <code>client.c</code> · recette · Valgrind · TSan</td>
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

**Obligatoires (EX-01 → EX-17)**

- ✅ Port et capacité configurables, `strtol` contrôlé
- ✅ Un thread détaché par client, contexte sur le tas
- ✅ `MAX_CLIENTS` atomique (check-then-act) + `BUSY`
- ✅ Reconstitution des lignes fragmentées ou groupées
- ✅ `ERR 413` + resynchronisation, fermeture au 3e
- ✅ Envoi complet, protection SIGPIPE
- ✅ Inactivité 60 s → `ERR 408 TIMEOUT`
- ✅ Point de sortie unique par session
- ✅ Journal horodaté, thread-safe, neutralisé
- ✅ Client interactif + mode `-frag <n>`

</td><td width="50%" valign="top">

**Bonus (+1 max)**

- ⭐ `LAST <k>` : tampon circulaire des 10 dernières alertes
- ⭐ Arrêt propre sur `SIGINT` / `SIGTERM` : plus d'`accept`, attente des sessions
- ⭐ Limite de connexions par adresse IP (`max_par_ip`)

**En plus**

- 🔒 Erreurs explicites `BAD_SOURCE`, `TOO_MANY_ARGS`, `BAD_ARG`, `BAD_CHAR`
- 🧪 39 tests unitaires du protocole, sans réseau
- 🐳 Environnement Docker identique à la CI

</td></tr>
</table>

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Démo

<div align="center">
<img src="assets/terminal.svg" alt="Session SOC-Collect animée" width="92%"/>
<br/><sub>Illustration animée ; les formats de réponse et de journal sont ceux du serveur (voir <code>tests/resultats.txt</code> pour des sorties réelles).</sub>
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
        PROTO[protocole.c<br/>traiter_commande]
        NET[net_util.c<br/>lire_ligne / envoyer_tout]
    end
    subgraph Ressources partagées
        CL[(verrou_clients)]
        ET[(verrou_etat)]
        JO[(verrou_journal<br/>soc.log)]
    end
    IDS & FW & AV -->|TCP :7000| MAIN
    MAIN -->|pthread_create + detach| T1 & T2 & T3
    MAIN --> CL
    T1 & T2 & T3 --> NET
    T1 & T2 & T3 --> PROTO
    PROTO --> ET & JO
```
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
    participant E as etat.c
    participant J as journal.c
    S->>P: connect()
    P->>E: reserver_place() [verrou_clients]
    P->>T: pthread_create + detach
    T->>S: HELLO SOC-Collect v1
    S->>T: ALERT CRIT edr-07 Ransomware
    T->>E: enregistrer_alerte() [verrou_etat] -> id 1
    T->>J: [CRIT] ALERT id=1 [verrou_journal]
    T->>S: OK 1
    S->>T: QUIT
    T->>S: BYE
    T->>E: liberer_place() [verrou_clients]
```
</details>

<details>
<summary><b>Synchronisation des ressources</b></summary>

```mermaid
%%{init: {'theme':'base','themeVariables':{'primaryColor':'#14060a','primaryTextColor':'#ffffff','primaryBorderColor':'#ff1f3d','lineColor':'#ff1f3d','fontFamily':'monospace'}}}%%
flowchart TB
    R["Règle : UN seul verrou tenu à la fois<br/>(interblocage impossible)"]
    A["verrou_clients<br/>nb_clients · table IP · cond_sessions"] -->|ordre global documenté| B["verrou_etat<br/>id · compteurs · anneau LAST"] -->|ordre global documenté| C["verrou_journal<br/>FILE* soc.log"]
    R -.-> A & B & C
```

| Mutex | Protège | Jamais sous ce verrou |
|---|---|---|
| `verrou_clients` | `nb_clients`, table par IP | `recv`, `send`, `sleep`, disque, autre verrou |
| `verrou_etat` | id, compteurs, anneau `LAST` | `recv`, `send`, `sleep`, disque, autre verrou |
| `verrou_journal` | écriture de `soc.log` + stderr | autre verrou |

</details>

## ▌ Arborescence

```text
SOC-Collect/
├── serveur.c            main, accept, gerer_client, signaux          (Marwan)
├── net_util.c/.h        lire_ligne, envoyer_tout, repondre           (Marwan)
├── commun.h             constantes, contexte_client_t                (Marwan)
├── protocole.c/.h       traiter_commande : ALERT STATS QUIT LAST     (Samy)
├── etat.c/.h            état partagé, mutex, ORDRE DES VERROUS       (Samy · Marwan)
├── journal.c/.h         journaliser thread-safe et neutralisé        (Joseph)
├── client.c             client interactif, -frag <n>                 (Joseph)
├── Makefile             all clean tsan asan unit test valgrind ...   (Marwan)
├── RAPPORT.md           analyse sécurité + note de synthèse DSI      (équipe)
├── tests/
│   ├── scenario.sh      recette T1..T10 + compléments + bonus        (Joseph)
│   ├── test_protocole.c tests unitaires sans réseau                  (Samy)
│   ├── tsan.sh · capacite.sh · contre_experience_sigpipe.sh
│   └── resultats.txt · valgrind.txt · tsan.txt · extrait_soc.log · capacite.txt · sigpipe.txt
├── docs/                ARCHITECTURE PROTOCOL SECURITY CONTRIBUTING ROADMAP
│                        RESPONSABILITES GITHUB_SETUP CONFORMITE
├── assets/              SVG animés du README (+ generer_svg.py)
├── docker/Dockerfile    environnement Linux de recette
└── .github/             CI, modèles d'issues et de pull request
```

<img src="assets/divider.svg" width="100%" alt=""/>

## ▌ Démarrage rapide

**Prérequis** : Linux, WSL ou macOS, `gcc`, `make`, `nc` (netcat-openbsd) ; pour la recette complète : `valgrind`, `procps`.

```bash
# Ubuntu / WSL
sudo apt install build-essential valgrind netcat-openbsd procps

git clone https://github.com/C17-cyber/SOC-Collect.git
cd SOC-Collect
make                 # ./serveur et ./client, zéro avertissement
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

| Cible | Effet |
|---|---|
| `make` / `make all` | `./serveur`, `./client` |
| `make clean` | supprime binaires et objets |
| `make tsan` | `./serveur_tsan` (`-fsanitize=thread`) |
| `make asan` | `./serveur_asan` (`-fsanitize=address,undefined`) |
| `make unit` | tests unitaires du protocole |
| `make test` | recette complète → `tests/resultats.txt` |
| `make test-rapide` | recette sans l'attente de 60 s |
| `make valgrind` | T10 → `tests/valgrind.txt` |
| `make test-tsan` | recette sous TSan → `tests/tsan.txt` |
| `make capacite` | mesures 4 / 50 / 200 clients → `tests/capacite.txt` |
| `make sigpipe` | contre-expérience EX-09 → `tests/sigpipe.txt` |
| `make help` | liste des cibles |

## ▌ Client et mode fragmenté

```bash
./client 127.0.0.1 7000             # interactif : une commande par ligne
./client 127.0.0.1 7000 -frag 2     # chaque ligne envoyée par morceaux de 2 octets, 100 ms entre deux
```

Le client affiche la bannière, envoie chaque ligne avec `envoyer_tout()`, affiche tout ce que le serveur renvoie (y compris `LAST … END`, `ERR 408 TIMEOUT`, `BYE`) et se termine avec le code **2** si le serveur répond `BUSY`. Le mode `-frag` prouve que le serveur reconstitue les messages.

## ▌ Protocole

| Commande | Réponse | Erreurs |
|---|---|---|
| *(connexion)* | `HELLO SOC-Collect v1` | `BUSY` puis fermeture |
| `ALERT <INFO\|WARN\|CRIT> <source> <message>` | `OK <id>` | `ERR 400 BAD_LEVEL`, `ERR 400 MISSING_ARG`, `ERR 400 BAD_SOURCE` |
| `STATS` | `STATS total=<n> info=<n> warn=<n> crit=<n> actifs=<n>` | `ERR 400 TOO_MANY_ARGS` |
| `QUIT` | `BYE` puis fermeture | `ERR 400 TOO_MANY_ARGS` |
| `LAST <k>` ⭐ | `k` lignes `#<id> <date> <niveau> <source> <ip:port> <message>` puis `END` | `ERR 400 MISSING_ARG`, `ERR 400 BAD_ARG` |
| *(autre)* | — | `ERR 400 UNKNOWN_CMD` (session maintenue) |
| *(ligne > 255 octets)* | — | `ERR 413 LINE_TOO_LONG` (fermeture au 3e) |
| *(60 s sans rien)* | — | `ERR 408 TIMEOUT` puis fermeture |

`source` : 1 à 32 caractères `[A-Za-z0-9_-]`. `message` : le reste de la ligne, espaces compris. Spécification complète : [docs/PROTOCOL.md](docs/PROTOCOL.md).

<details>
<summary><b>Exemple de session réelle (nc)</b></summary>

```console
$ printf 'ALERT WARN ids-01 Scan de ports\nFOO\nSTATS\nLAST 2\nQUIT\n' | nc -N 127.0.0.1 7000
HELLO SOC-Collect v1
OK 1
ERR 400 UNKNOWN_CMD
STATS total=1 info=0 warn=1 crit=0 actifs=1
#1 2026-12-07T17:23:50 WARN ids-01 127.0.0.1:32792 Scan de ports
END
BYE
```

Journal correspondant (`soc.log`) :

```text
2026-12-07T17:23:50 [INFO] s=2 127.0.0.1:32792 CONNECT
2026-12-07T17:23:50 [WARN] s=2 127.0.0.1:32792 ALERT id=1 source=ids-01 msg=Scan de ports
2026-12-07T17:23:50 [WARN] s=2 127.0.0.1:32792 PROTO ERR 400 UNKNOWN_CMD ligne=FOO
2026-12-07T17:23:50 [INFO] s=2 127.0.0.1:32792 DISCONNECT cause=QUIT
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

| Menace | Contre-mesure | Exigence | Preuve |
|---|---|---|---|
| 💥 Débordement de tampon | lecture bornée à `MAX_LIGNE`, `ERR 413`, resynchronisation | EX-06, EX-07 | T5, C13 (100 000 octets), Valgrind, ASan |
| 🧨 Entrée malformée | analyse stricte, `strtol` contrôlé, octet nul rejeté | EX-11 | C01–C09, `make unit` |
| 🌊 Saturation | `MAX_CLIENTS` + `BUSY`, aucun thread au-delà ; limite par IP | EX-04 | T6, B2 |
| 🐌 Connexion muette | `SO_RCVTIMEO` 60 s → `ERR 408` | EX-10 | T8 |
| 🏁 Condition de course | test + incrément dans la même section critique | EX-04, EX-13 | T7, TSan |
| 🔒 Interblocage | un verrou à la fois, ordre global documenté | EX-14 | `etat.h`, TSan |
| ☠️ SIGPIPE | `SIG_IGN` + `MSG_NOSIGNAL` | EX-09 | C16 + contre-expérience : sans protection, le serveur meurt |
| 🕳️ Fuites | point de sortie unique `goto fin` | EX-12 | T10, C17 |
| 🖋️ Falsification du journal | contrôle → `\xNN` avant écriture | EX-15 | C15 |

> [!TIP]
> La contre-expérience `make sigpipe` compile une copie du serveur **sans** protection SIGPIPE et rejoue le même scénario : la copie meurt sans laisser de trace, le serveur du dépôt journalise `send errno=32` et continue. Résultat : [tests/sigpipe.txt](tests/sigpipe.txt).

## ▌ Tests et preuves

Recette complète exécutée le **2026-12-07** dans un conteneur **Ubuntu 24.04** (gcc 13.3.0, Valgrind 3.22.0, noyau WSL2 6.6.87.2) :

| Campagne | Résultat | Fichier |
|---|---|---|
| `make test` (T1–T10 + C01–C19 + B1–B3) | **32 tests · 32 PASS · 0 FAIL · 0 SKIP** | [tests/resultats.txt](tests/resultats.txt) |
| `make unit` | **39 tests · 0 échec** | sortie de `make unit` |
| Valgrind (T10, 20 connexions) | `All heap blocks were freed` · `3 open (3 std)` · `0 errors` | [tests/valgrind.txt](tests/valgrind.txt) |
| ThreadSanitizer (recette sans T8/T10) | **0 rapport** · 0 FAIL | [tests/tsan.txt](tests/tsan.txt) |
| ASan + UBSan (recette sans T8/T10) | **0 rapport** · 0 FAIL | — |
| Journal | 30+ lignes : connexions, BUSY, erreurs, timeout, déconnexions | [tests/extrait_soc.log](tests/extrait_soc.log) |

<details>
<summary><b>Détail des tests officiels</b></summary>

| Test | Attendu (sujet) | Obtenu |
|---|---|---|
| T1 Bannière | `HELLO <service> v1` | `HELLO SOC-Collect v1` |
| T2 Commande nominale | `OK ...` | `OK 1` + ligne ALERT journalisée |
| T3 Commande inconnue | `ERR 400 UNKNOWN_CMD`, session maintenue | idem, STATS répond ensuite |
| T4 Fragmentation | une seule réponse STATS | 1 STATS, aucune erreur |
| T5 Ligne trop longue | `ERR 413`, commande suivante OK | idem |
| T6 Saturation | exactement 2 BUSY, compteur revient à 0 | 2 BUSY, 5 threads, `actifs=1` (la session de contrôle) |
| T7 Concurrence | ids distincts | 4 × 100 ALERT simultanées → 400 id distincts |
| T8 Inactivité | `ERR 408 TIMEOUT` après 60 s | idem (≈ 60 s, durée exacte dans `resultats.txt`) |
| T9 Déconnexion brutale | pas de plantage, DISCONNECT | idem |
| T10 Fuites | 0 octet perdu, aucun descripteur client | idem |

</details>

> [!WARNING]
> ThreadSanitizer ne voit que les entrelacements réellement exécutés : zéro rapport est un indice fort, **pas une preuve**. Sur les noyaux récents (`vm.mmap_rnd_bits=32`), le TSan de GCC 13 exige `setarch -R` (géré par `tests/tsan.sh`).

## ▌ Capacité mesurée

Mesures réelles (`make capacite`) avec `ulimit -s` = 8 192 Kio :

| max_clients | Threads | RSS | VSZ | VSZ théorique (threads × 8 Mio) | BUSY / 2 tentatives | STATS aller-retour (moy.) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| 4 | 5 | 1,5 Mio | 34,7 Mio | 32 Mio | 2 | 0,17 ms |
| 50 | 51 | 1,8 Mio | 402,8 Mio | 400 Mio | 2 | 0,17 ms |
| 200 | 201 | 5,0 Mio | 1 603,4 Mio | 1 600 Mio | 2 | 0,18 ms |

La **mémoire virtuelle** suit exactement la théorie (8 Mio de pile **réservés** par thread) ; la **mémoire résidente** reste minime, car seules les pages de pile réellement touchées sont allouées. Analyse complète dans [RAPPORT.md](RAPPORT.md#6-mesures-de-capacité).

## ▌ Documentation

| Document | Contenu |
|---|---|
| [RAPPORT.md](RAPPORT.md) | contexte, architecture, protocole, menaces + preuves, questions, mesures, risques, **note DSI** |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | modules, structures, cycle de vie, synchronisation, erreurs, signaux |
| [docs/PROTOCOL.md](docs/PROTOCOL.md) | spécification du protocole, erreurs, limites exactes |
| [docs/SECURITY.md](docs/SECURITY.md) | modèle de menace, contre-mesures, risques résiduels |
| [docs/CONFORMITE.md](docs/CONFORMITE.md) | matrice EX-01..EX-17 et T1..T10 → fichier, responsable, test, preuve |
| [docs/RESPONSABILITES.md](docs/RESPONSABILITES.md) | fiches de mission de Marwan, Samy, Joseph |
| [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) | branches, commits, PR, relecture |
| [docs/GITHUB_SETUP.md](docs/GITHUB_SETUP.md) | permissions, protection, labels, jalons, 21 tickets |
| [docs/ROADMAP.md](docs/ROADMAP.md) | jalons J0–J5 et checkpoints C0–C5 |

## ▌ Roadmap

| Jalon | Contenu | Checkpoint |
|---|---|---|
| J0 Lancement | dépôt, Makefile, en-têtes, contrat d'interface | C0 ✅ |
| J1 Socle réseau | socket, bannière, `lire_ligne`, `envoyer_tout`, client | C1 ✅ |
| J2 Concurrence | threads, `MAX_CLIENTS`, sortie unique, journal | C2 ✅ |
| J3 Protocole métier | ALERT, STATS, QUIT, état partagé | C3 ✅ |
| J4 Durcissement & recette | 413, SIGPIPE, timeout, Valgrind, TSan | C4 ✅ |
| J5 Synthèse SI | mesures, risques, note DSI | C5 ✅ (à relire) |

Détail et suites possibles : [docs/ROADMAP.md](docs/ROADMAP.md).

## ▌ Workflow Git

```mermaid
%%{init: {'theme':'base','gitGraph':{'mainBranchName':'main'},'themeVariables':{'git0':'#ff1f3d','git1':'#b3001b','git2':'#7a0013','git3':'#ff5f6d','gitBranchLabel0':'#ffffff','gitBranchLabel1':'#ffffff','gitBranchLabel2':'#ffffff','gitBranchLabel3':'#ffffff'}}}%%
gitGraph
    commit id: "J0 init"
    branch feature/marwan-network
    branch feature/samy-protocol
    branch feature/joseph-security
    checkout feature/marwan-network
    commit id: "J1 socket + net_util"
    checkout feature/joseph-security
    commit id: "J1 client -frag"
    checkout main
    merge feature/marwan-network id: "PR #1"
    merge feature/joseph-security id: "PR #2"
    checkout feature/samy-protocol
    commit id: "J3 ALERT STATS QUIT"
    checkout main
    merge feature/samy-protocol id: "PR #3"
    commit id: "v1.0" type: HIGHLIGHT
```

`main` est protégée : tout passe par une **Pull Request** relue (1 approbation, conversations résolues) et validée par la CI. Chaque membre publie **son propre** travail. Règles : [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md).

## ▌ Limites connues

> [!CAUTION]
> - **Pas de TLS** : alertes lisibles et modifiables sur le réseau.
> - **Pas d'authentification des sondes** : n'importe quel hôte peut émettre des alertes.
> - **Pas d'intégrité cryptographique** du journal ni des alertes.
> - **`SO_RCVTIMEO` est un délai par `recv()`** : un client qui envoie 1 octet toutes les 59 s n'est jamais déconnecté (Slowloris lent).
> - **Un thread par client** : 8 Mio de mémoire virtuelle par session ; au-delà de quelques centaines de sondes, préférer un pool de threads ou `epoll`.
> - **État en mémoire** : compteurs et `LAST` sont perdus au redémarrage (le journal persiste).
> - **Limite par IP désactivée par défaut** (3e argument).

<img src="assets/divider.svg" width="100%" alt=""/>

<div align="center">
<sub>
SOC-Collect · ESGI Lyon · Bachelor 3 · 2026-2027 · Marwan · Samy · Joseph<br/>
Licence : aucune licence n'a encore été choisie par l'équipe.
</sub>
</div>
