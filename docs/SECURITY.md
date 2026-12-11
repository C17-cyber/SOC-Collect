# Sécurité de SOC-Collect

> Coordination : **Joseph** (analyse de sécurité, registre des risques). Chaque responsable rédige les mécanismes de son périmètre. Ce serveur est un **projet pédagogique** : pas de chiffrement, pas d'authentification des sondes, pas d'intégrité cryptographique des alertes.
>
> État : les sections 2.1 (socle réseau, Marwan) et 2.3 (journal et client, Joseph) sont rédigées et prouvées sur la version actuelle ; la section 2.2 (protocole et état, Samy) l'est aussi depuis l'intégration de `protocole.c` et `etat.c`.

## 1. Modèle de menace

| Actif | Pourquoi il compte |
|---|---|
| Disponibilité du collecteur | Sans lui, les alertes des sondes sont perdues |
| Intégrité des compteurs et des identifiants | Les analystes décident sur ces chiffres |
| Intégrité du journal `soc.log` | Base de l'investigation après incident |
| Processus serveur | Un plantage coupe toutes les sondes |

**Attaquant considéré** : tout hôte capable d'ouvrir une connexion TCP vers le port du service (réseau interne). Il peut envoyer n'importe quels octets, ouvrir beaucoup de connexions, ne rien envoyer, se déconnecter brutalement.

**Hors périmètre** (à confirmer par l'équipe) : écoute du réseau, usurpation de sonde, attaquant local sur la machine du serveur, déni de service volumétrique au niveau réseau.

## 2. Mécanismes

### 2.1 Socle réseau — *Marwan* (disponible)

| Menace (sujet 3.1) | Contre-mesure | Exigence | Preuve (`tests/socle_resultats.txt`) |
|---|---|---|---|
| Débordement de tampon | `recv()` jamais plus grand que la place libre de `tampon_ligne_t` ; `ERR 413` ; octets jetés jusqu'au `\n` suivant ; fermeture au 3e | EX-06, EX-07 | R05 (1 000 et 100 000 octets), R06, R14 (Valgrind 0 erreur), ASan |
| Octet nul dans une ligne | ligne rejetée avant le protocole (`ERR 400 BAD_CHAR`) | 3.1 | recette S3 (`ERR 400 BAD_CHAR`, session maintenue) |
| Saturation | `MAX_CLIENTS` : test + incrément sous `verrou_clients` ; `BUSY` sans thread ; bonus : limite par IP | EX-04 | R07 (5 threads pour 4 sessions, 2 `BUSY`), R08 |
| Connexion muette | `SO_RCVTIMEO` 60 s → `ERR 408 TIMEOUT` ; `SO_SNDTIMEO` 10 s contre un client qui ne lit plus | EX-10 | R11 (60,1 s) |
| Arrêt brutal (SIGPIPE) | `SIGPIPE` ignoré + `MSG_NOSIGNAL` | EX-09 | R10 (`send errno=32`, serveur vivant) ; contre-expérience `make sigpipe` (`tests/sigpipe.txt`) : sans protection, le serveur meurt |
| Fuite de descripteurs / mémoire | point de sortie unique `fin:` ; nettoyage par le thread principal si `malloc`/`pthread_create` échoue | EX-12 | R09, R12, R14 |

Fonctions évitées dans le socle : `atoi` (→ `strtol` contrôlé), `sprintf` (→ `vsnprintf` + contrôle de troncature), `strerror` dans le journal (→ numéro `errno`).

### 2.2 Protocole et état partagé — *Samy*

| Menace | Contre-mesure | Exigence | Preuve |
|---|---|---|---|
| Entrée malformée | découpage par `strcspn` sur la ligne en lecture seule (pas de `strtok`), `strtol` entièrement contrôlé (pas d'`atoi`), source `[A-Za-z0-9_-]{1,32}` vérifiée en ASCII, validation complète avant tout effet, `ERR 400 <MOTIF>` explicite | EX-11 | P02, P07, P09 (37 cas), M1 ; compteurs inchangés après une entrée invalide |
| Condition de course | données `static` dans `etat.c`, un seul `verrou_etat` ; id + compteur + historique dans la même section critique ; compteurs copiés sous ce verrou | EX-13 | P12 (8 000 ids distincts), P13, T7 ; TSan 0 rapport ; contre-expérience sans verrou : TSan signale la course |
| Interblocage | ordre global documenté en tête de `etat.h` ; aucun chemin ne tient deux verrous (`journaliser()` et `serveur_clients_actifs()` appelées hors `verrou_etat`) | EX-14 | lecture de code ; tests concurrents terminés sans blocage |
| Injection vers le terminal d'un analyste (`LAST`) | octets de contrôle d'un message rendus en `?` dans la réponse `LAST` | 3.1 | P08 |
| Réponse tronquée | taille maximale de `LAST 10` calculée (3 154 < 4 096) ; sinon `ERR 500 INTERNAL` | EX-08 | P10 (tampon réduit, aucun débordement) |

### 2.3 Journal et client — *Joseph*

Preuves : `make test-journal` (J01 à J10, aussi sous Valgrind, TSan et ASan/UBSan) et `tests/resultats.txt` (`make test`).

| Menace | Contre-mesure | Exigence | Preuve |
|---|---|---|---|
| Falsification du journal (fausse ligne injectée par `\n`, `\r`, séquence ANSI) | tout octet de contrôle, non ASCII ou `\` est remplacé par `\xNN` dans le message, le niveau et l'IP, **avant** l'écriture ; `\` est lui-même échappé, donc une séquence `\xNN` reçue du client ne peut pas être confondue avec une séquence produite par le journal | EX-15 | J04 (fausse ligne `\n2026-01-01T00:00:00 [CRIT] ...` → une seule ligne, `\x0a`) ; S2 (envoi réseau : 0 fausse ligne, 0 ligne non conforme) |
| Journal illisible (lignes entrelacées) | ligne entière préparée hors verrou, puis **un seul** `fputs` par destination sous le mutex dédié `g_mutex` | EX-15 | J09 : 8 threads × 2 000 lignes, chaque ligne intacte et dans l'ordre de son thread, dans le fichier **et** sur stderr ; TSan 0 rapport |
| Course sur l'état du journal | `g_fichier` et le compteur d'échecs ne sont lus ou modifiés que sous `g_mutex` | EX-15 | J10 : échecs simultanés, compteur exact ; contre-expérience : sans le mutex, TSan signale une *data race* (`journal.c`, `journaliser`) |
| Lecture du journal par un autre compte | création `open(..., 0600)` ; fichier existant ramené à 0600 ; `O_NOFOLLOW` (pas de lien symbolique piégé) ; `O_CLOEXEC` | EX-15 | J07 ; S1 (`soc.log` en 600) |
| Horodatage corrompu entre threads | `localtime_r()` (réentrante), `tzset()` appelé une fois avant les threads | EX-15 | J01 ; lecture de code |
| Message trop long | `vsnprintf` borné à 1 023 octets, retour contrôlé ; troncature signalée par ` [tronque]`, jamais muette | EX-15 | J05 (5 000 octets, 1 023 octets exacts, 1 023 octets de contrôle) |
| Client bloqué par le serveur | `poll()` sur stdin et la socket : `BUSY`, `ERR 408` et la fermeture par le serveur sont vus immédiatement ; `MSG_NOSIGNAL` via `envoyer_tout()` | EX-16 | C3 (`BUSY`, code 3) ; C4 (fermeture détectée alors que stdin reste ouvert) |

**Politique de journalisation** :

- **Événements journalisés** : ceux du socle (`START`, `CONNECT`, `DISCONNECT cause=...`, `BUSY refuse`, `LINE_TOO_LONG (n/3)`, `TIMEOUT`, `PROTO ERR 400 BAD_CHAR`, erreurs système `errno=<n>`, `SHUTDOWN`, `STOP`) et ceux du protocole (alertes acceptées : identifiant, niveau, source, IP:port, message).
- **Format** : `2026-12-07T14:03:12 [WARN] s=12 127.0.0.1:51368 BUSY refuse` (heure locale, niveau, numéro de session, IP:port) ; `s=- serveur` pour un événement sans session.
- **Absence de secrets** : le journal ne peut pas deviner ce qui est secret ; les appelants ne lui passent ni mot de passe, ni clé, ni jeton. Le thème A ne transporte aucun secret ; le contenu des alertes est journalisé tel quel (neutralisé), car il est la donnée métier.
- **Si `soc.log` ne peut plus être écrit** (disque plein, fichier supprimé, erreur d'E/S) : le serveur **continue** ; chaque événement reste écrit sur stderr ; un avertissement `journal : ecriture fichier impossible errno=<n> (<k> echec(s))` est émis au premier échec puis tous les 100 échecs ; l'indicateur d'erreur est effacé pour reprendre dès que possible (J06, J10). Si `soc.log` ne peut pas être **ouvert** au démarrage, le serveur refuse de démarrer (`serveur.c`).
- **Limites** : pas de rotation, pas de signature ni de chaînage cryptographique (un attaquant **local** peut modifier le fichier), pas d'envoi vers un collecteur central (syslog/SIEM). Voir [RAPPORT.md](../RAPPORT.md#5-questions), question 2.

## 3. Risques résiduels connus (socle)

| Risque | Impact | Correction possible |
|---|---|---|
| Pas de TLS | alertes lisibles et modifiables sur le réseau | TLS 1.3, idéalement mutuel |
| Pas d'authentification des sondes | fausses alertes | certificat client ou jeton par sonde |
| Slowloris lent | 1 octet toutes les 59 s garde une place indéfiniment | échéance absolue par ligne (`poll` + temps restant), ticket #27 |
| Limite par IP désactivée par défaut | un seul hôte peut occuper toutes les places | activer `max_par_ip` ; derrière un NAT, liste blanche |
| Un thread par client | 8 Mio de VSZ par session ; limite système de threads | pool de threads + file bornée, ou `epoll` |
| Écoute sur toutes les interfaces | service plus exposé que nécessaire | lier à l'interface d'administration, pare-feu |

Registre complet (probabilité × impact) : à établir par Joseph dans [RAPPORT.md](../RAPPORT.md#7-registre-des-risques).

## 4. Procédure de vérification

```bash
make                    # zéro avertissement (-Wall -Wextra -Werror)
make test-socle         # socle réseau R01..R14 -> tests/socle_resultats.txt
make sigpipe            # contre-expérience EX-09 -> tests/sigpipe.txt
make tsan && PREFIXE_SERVEUR="setarch -R" SERVEUR=$PWD/serveur_tsan bash tests/socle_reseau.sh --rapide --sans-valgrind
make asan && SERVEUR=$PWD/serveur_asan bash tests/socle_reseau.sh --rapide --sans-valgrind
make unit               # Samy, quand tests/test_protocole.c existe
make test-journal       # journal J01..J10, puis sous Valgrind
make test-journal-tsan  # idem sous ThreadSanitizer
make test-journal-asan  # idem sous AddressSanitizer + UBSan
make test               # recette T1..T10 + S1..S4, M1, C1..C4 -> tests/resultats.txt
make tsan && SERVEUR=$PWD/serveur_tsan bash tests/scenario.sh --rapide --sans-valgrind
make asan && SERVEUR=$PWD/serveur_asan bash tests/scenario.sh --rapide --sans-valgrind
```

> [!NOTE]
> ThreadSanitizer ne voit que les entrelacements réellement exécutés : zéro rapport est un indice fort, pas une preuve.

> [!WARNING]
> Sur les noyaux récents (`vm.mmap_rnd_bits=32`), le TSan de GCC 13 échoue avec `unexpected memory mapping`. Localement : lancer le serveur avec `setarch -R` (variable `PREFIXE_SERVEUR` des scripts) ; en Docker, `--security-opt seccomp=unconfined` ; en CI, `vm.mmap_rnd_bits=28`.

Les tests de saturation ne doivent être lancés **que sur 127.0.0.1**, contre un serveur lancé par le script lui-même.
