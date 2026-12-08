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

- [ ] `make all` : zéro avertissement
- [ ] `make unit`
- [ ] `make test-rapide` (ou `make test`)
- [ ] `make valgrind` si la gestion mémoire/descripteurs est touchée
- [ ] `make test-tsan` si un mutex ou l'état partagé est touché

## Vérifications de sécurité

- [ ] Aucune lecture/écriture hors bornes (tailles vérifiées, `snprintf` contrôlé)
- [ ] Pas de `atoi`, `strtok`, `gets`, `sprintf`, `localtime` non réentrant
- [ ] Aucun appel bloquant (`recv`, `send`, `sleep`, disque) sous un mutex
- [ ] Jamais deux verrous tenus en même temps (ordre : voir `etat.h`)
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
