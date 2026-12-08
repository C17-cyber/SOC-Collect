# Sécurité de SOC-Collect

> Coordination : **Joseph** (analyse de sécurité, registre des risques). Chaque responsable rédige les mécanismes de son périmètre. Ce serveur est un **projet pédagogique** : pas de chiffrement, pas d'authentification des sondes, pas d'intégrité cryptographique des alertes.
>
> État : la section 2.1 (socle réseau, Marwan) est rédigée et prouvée sur la version actuelle ; les sections marquées ✍️ sont à rédiger avec les modules de Samy et Joseph.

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
| Octet nul dans une ligne | ligne rejetée avant le protocole (`ERR 400 BAD_CHAR`) | 3.1 | lecture de `serveur.c` (test dédié : ✍️ recette) |
| Saturation | `MAX_CLIENTS` : test + incrément sous `verrou_clients` ; `BUSY` sans thread ; bonus : limite par IP | EX-04 | R07 (5 threads pour 4 sessions, 2 `BUSY`), R08 |
| Connexion muette | `SO_RCVTIMEO` 60 s → `ERR 408 TIMEOUT` ; `SO_SNDTIMEO` 10 s contre un client qui ne lit plus | EX-10 | R11 (60,1 s) |
| Arrêt brutal (SIGPIPE) | `SIGPIPE` ignoré + `MSG_NOSIGNAL` | EX-09 | R10 (`send errno=32`, serveur vivant) ; contre-expérience `make sigpipe` (`tests/sigpipe.txt`) : sans protection, le serveur meurt |
| Fuite de descripteurs / mémoire | point de sortie unique `fin:` ; nettoyage par le thread principal si `malloc`/`pthread_create` échoue | EX-12 | R09, R12, R14 |

Fonctions évitées dans le socle : `atoi` (→ `strtol` contrôlé), `sprintf` (→ `vsnprintf` + contrôle de troncature), `strerror` dans le journal (→ numéro `errno`).

### 2.2 Protocole et état partagé — *Samy* ✍️

| Menace | Contre-mesure | Exigence | Preuve |
|---|---|---|---|
| Entrée malformée | ✍️ | EX-11 | ✍️ |
| Condition de course | ✍️ | EX-13 | ✍️ (T7, TSan) |
| Interblocage | ✍️ | EX-14 | ✍️ |

### 2.3 Journal et client — *Joseph* ✍️

| Menace | Contre-mesure | Exigence | Preuve |
|---|---|---|---|
| Falsification du journal | ✍️ | EX-15 | ✍️ |
| Journal illisible (lignes entrelacées) | ✍️ | EX-15 | ✍️ |

**Politique de journalisation** ✍️ : événements journalisés, absence de secrets, comportement si `soc.log` ne peut plus être écrit.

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
make test               # Joseph, quand tests/scenario.sh existe
```

> [!NOTE]
> ThreadSanitizer ne voit que les entrelacements réellement exécutés : zéro rapport est un indice fort, pas une preuve.

> [!WARNING]
> Sur les noyaux récents (`vm.mmap_rnd_bits=32`), le TSan de GCC 13 échoue avec `unexpected memory mapping`. Localement : lancer le serveur avec `setarch -R` (variable `PREFIXE_SERVEUR` des scripts) ; en Docker, `--security-opt seccomp=unconfined` ; en CI, `vm.mmap_rnd_bits=28`.

Les tests de saturation ne doivent être lancés **que sur 127.0.0.1**, contre un serveur lancé par le script lui-même.
