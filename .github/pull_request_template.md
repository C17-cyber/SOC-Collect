## Résumé

<!-- Ce que change cette PR, en 2 à 4 lignes. -->

## Issue associée

Closes #

## Exigences du sujet concernées

<!-- Ex. EX-04, EX-12, T6 -->

## Type de changement

- [ ] Fonctionnalité (exigence EX-xx)
- [ ] Correction de bug
- [ ] Sécurité / durcissement
- [ ] Tests / recette
- [ ] Documentation / rapport
- [ ] Bonus (LAST, SIGINT, limite par IP)

## Tests réalisés

<!-- Coller la sortie réelle (extraits), pas un résumé. -->

- [ ] `make all` : zéro avertissement (ligne `Modules :` jointe)
- [ ] `make test-socle-rapide` (ou `make test-socle`) : le socle reste à 0 FAIL
- [ ] `make unit` (dès que `tests/test_protocole.c` existe)
- [ ] `make test` (dès que `tests/scenario.sh` existe)
- [ ] `make tsan` + tests si un mutex ou l'état partagé est touché

## Vérifications de sécurité

- [ ] Aucune lecture/écriture hors bornes (tailles vérifiées, `snprintf` contrôlé)
- [ ] Pas de `atoi`, `strtok`, `gets`, `sprintf`, `localtime` non réentrant
- [ ] Aucun appel bloquant (`recv`, `send`, `sleep`, disque) sous un mutex
- [ ] Ordre global des verrous respecté (voir `etat.h`)
- [ ] Toute donnée client journalisée passe par `journaliser()` (neutralisation)
- [ ] Aucun chemin d'erreur ne saute le point de sortie unique (`goto fin`)
- [ ] Aucun secret dans le code, le journal ou les preuves

## Checklist

- [ ] Le code compile sur Linux/WSL avec `make`
- [ ] Les commentaires expliquent le *pourquoi*
- [ ] `docs/CONFORMITE.md` mis à jour si une exigence change de statut
- [ ] Je peux expliquer chaque ligne modifiée à l'enseignant

## Relecture

- Relecteur assigné : @
- [ ] Relecture croisée faite avec la grille sécurité 3.1 du sujet

## Validation finale (Team Leader)

- [ ] CI verte
- [ ] Conversations résolues
- [ ] Fusion par le Team Leader
