# Intégration des modules et stubs temporaires

> Responsable : **Marwan**. Comment le socle compile sans les modules de Samy et Joseph, et comment ceux-ci le remplacent.

## 1. Principe

| Module | Fichier réel (responsable) | Stub temporaire | Comportement du stub |
|---|---|---|---|
| Protocole métier | `protocole.c` + `etat.c` (Samy) | `stubs/protocole_stub.c` | toute ligne → `ERR 501 NOT_IMPLEMENTED`, session maintenue |
| Journal | `journal.c` (Joseph) | `stubs/journal_stub.c` | écrit `[STUB] [NIVEAU] s=<session> message` sur stderr ; pas de fichier, pas d'horodatage, pas de mutex dédié, pas de neutralisation |
| Client | `client.c` (Joseph) | aucun | non compilé tant qu'il n'existe pas |

Le **Makefile choisit automatiquement** : si `protocole.c` existe à la racine, il compile `protocole.c` (+ `etat.c` s'il existe) à la place du stub ; si `journal.c` existe, il remplace le stub du journal ; si `client.c` existe, `make` produit aussi `./client`. `make etat-modules` (appelé par `make`) affiche ce qui est utilisé :

```text
Modules : protocole=STUB etat=absent journal=STUB client=absent
```

**Aucune modification du Makefile ni suppression de fichier n'est nécessaire** pour intégrer un module : il suffit d'ajouter son fichier. Les stubs ne sont dans aucun fichier que Samy ou Joseph doivent créer : aucun conflit Git.

## 2. Pour Samy

1. Sur `feature/samy-protocol`, créer `etat.c` et `protocole.c` (et compléter `etat.h`).
2. `make` doit afficher `protocole=reel etat=reel`.
3. `make test-socle` doit rester à 14/14 (le contrat réseau n'a pas changé) ; R03 vérifie une réponse par ligne.
4. Tests hors réseau : créer `tests/test_protocole.c` (avec son propre `main` et une définition de `serveur_clients_actifs()`), puis `make unit`.

## 3. Pour Joseph

1. Sur `feature/joseph-security`, créer `journal.c` : `make` doit afficher `journal=reel` ; `make test-socle` doit rester à 14/14 (les tests du socle lisent les événements sur stderr : le journal réel doit continuer à y écrire, comme l'exige EX-15).
2. Créer `client.c` : `make` produit `./client`.
3. Créer `tests/scenario.sh` : `make test` le lance et écrit `tests/resultats.txt`. La CI l'exécute automatiquement dès qu'il existe.

## 4. Version complète et retrait des stubs (Marwan, après fusion des deux branches)

```bash
make clean && make complet       # échoue tant qu'un module réel manque
make test-socle && make unit && make test
```

Quand `make complet` passe et que la recette est verte, une PR d'intégration (Marwan) :
1. supprime `stubs/` ;
2. retire du Makefile le choix réel/stub (les sources deviennent fixes) et la cible `etat-modules` ;
3. met à jour README, CONFORMITE et RAPPORT avec les résultats de la version complète.

## 4 bis. Retrait des stubs — réalisé (PR `feature/samy-protocol`)

Les trois modules réels (`protocole.c` + `etat.c`, `journal.c`, `client.c`) ont été validés ensemble (`make complet`, `make unit`, `make test-socle`, `make test`, TSan, ASan/UBSan, Valgrind) avant le retrait. Dans la même PR, sur demande de Marwan :

1. `stubs/` est supprimé ;
2. les sources du Makefile sont fixes (`SRC_METIER := protocole.c etat.c`, `SRC_JOURNAL := journal.c`) ;
3. la cible `etat-modules` est **conservée** : sa ligne `Modules : protocole=reel etat=reel journal=reel client=reel` est vérifiée par la CI et sert de preuve dans le journal de compilation ;
4. README, CONFORMITE et RAPPORT donnent les résultats de la version complète.

Les sections 1 à 4 ci-dessus décrivent la phase de développement progressif, conservée pour l'historique.

## 5. Ce que la CI vérifie à chaque phase

| Étape | Aujourd'hui | Quand le fichier existe |
|---|---|---|
| Compilation stricte | socle + stubs | modules réels |
| Tests du socle R01..R14 (dont Valgrind, 60 s) | exécutés | exécutés |
| Tests unitaires (`make unit`) | **NON APPLICABLE** (annotation) | exécutés |
| Recette T1..T10 (`make test`) | **NON APPLICABLE** (annotation) | exécutée |
| Version complète (`make complet`) | **NON APPLICABLE** (annotation) | exécutée |
| TSan / ASan | tests du socle | + recette |
