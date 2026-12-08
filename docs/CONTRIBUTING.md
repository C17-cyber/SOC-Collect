# Règles de contribution

> Valables pour Marwan, Samy et Joseph. Le Team Leader (Marwan) valide et fusionne.

## 1. Principes

1. **`main` ne reçoit que des Pull Requests** (protection active : 1 approbation, conversations résolues, pas de force push ni de suppression).
2. **Chacun publie son propre travail**, depuis son propre compte GitHub, avec sa propre identité Git. Aucun commit au nom d'un autre membre.
3. **Chacun doit pouvoir expliquer chaque ligne** qu'il pousse : l'enseignant interroge individuellement (modulateur « explication individuelle »).
4. Un code partiel mais propre vaut mieux qu'un code complet qui plante (règle du sujet).
5. Toute aide extérieure (y compris un outil d'assistance) est déclarée selon les règles de l'ESGI.

## 2. Environnement

Linux, WSL Ubuntu ou macOS. Sous Windows sans WSL, utiliser le conteneur fourni :

```bash
docker build -t soc-collect-dev docker
docker run --rm -it -v "$PWD":/src -w /src soc-collect-dev bash
# ThreadSanitizer dans Docker :
docker run --rm -it --security-opt seccomp=unconfined -v "$PWD":/src -w /src soc-collect-dev bash
```

Configurer **sa propre** identité une fois :

```bash
git config --global user.name  "Prénom Nom"
git config --global user.email "adresse-associee-a-votre-compte-github"
```

## 3. Branches

| Branche | Propriétaire | Contenu |
|---|---|---|
| `main` | protégée | version intégrée et validée |
| `feature/marwan-network` | Marwan | `serveur.c`, `net_util.*`, `commun.h`, `Makefile`, `stubs/`, `tests/socle_reseau.sh`, CI, README |
| `feature/samy-protocol` | Samy | `protocole.c`, `etat.c`, `etat.h`, `tests/test_protocole.c`, `docs/PROTOCOL.md` |
| `feature/joseph-security` | Joseph | `journal.c`, `client.c`, `tests/scenario.sh`, preuves de recette, `docs/SECURITY.md` |

Les en-têtes partagés (`protocole.h`, `journal.h`, `commun.h`, `net_util.h`) forment le contrat d'interface : toute modification se décide en équipe. Intégration des modules : [INTEGRATION.md](INTEGRATION.md).
| `fix/<sujet>` | qui corrige | correction ciblée |

Avant de commencer une tâche : `git switch <ma-branche> && git merge origin/main` (sur **sa** branche uniquement ; jamais de force push).

## 4. Commits

Format [Conventional Commits](https://www.conventionalcommits.org/fr/) :

```text
<type>(<portée>): <résumé à l'impératif, 72 caractères max>

Pourquoi ce changement (et l'exigence concernée : EX-xx, Tn).
```

| Type | Usage |
|---|---|
| `feat` | nouvelle exigence ou commande |
| `fix` | correction de bug |
| `sec` | durcissement de sécurité |
| `test` | recette, tests unitaires |
| `docs` | README, docs/, RAPPORT |
| `build` | Makefile, CI, Docker |
| `refactor` | sans changement de comportement |

Exemples : `feat(net): lire_ligne avec resynchronisation (EX-06, EX-07)`, `test(T7): 4 sondes x 100 ALERT simultanées`.

Le sujet impose **au moins un commit par jalon** (J0 à J5).

## 5. Conventions de code

- C11 (gnu), compilé avec `gcc -Wall -Wextra -Werror -g -pthread` : **zéro avertissement**.
- Noms en français, `snake_case` ; types suffixés `_t` ; constantes en `MAJUSCULES`.
- Indentation 4 espaces, accolade ouvrante sur la ligne pour les blocs, sur sa propre ligne pour les fonctions.
- Un commentaire explique le **pourquoi**, pas le quoi.
- Toute variable partagée est `static` dans son module et n'est accessible que via une fonction qui prend le verrou.
- Interdits : `atoi`, `strtok`, `gets`, `sprintf`, `strcpy`/`strcat` non bornés, `localtime`, appel bloquant sous mutex, deux mutex tenus en même temps.
- Toute valeur de retour système est testée.

## 6. Pull Request

1. Pousser sa branche : `git push -u origin feature/<moi>-<sujet>`.
2. Ouvrir la PR vers `main` (le modèle `.github/pull_request_template.md` se remplit automatiquement).
3. Coller la **sortie réelle** des tests dans la PR.
4. Demander la relecture à un autre membre (relecture croisée, grille sécurité 3.1 du sujet).
5. La CI doit être verte.
6. Le Team Leader fusionne (« Squash and merge » recommandé pour un historique lisible par jalon).

## 7. Relecture (code review)

Le relecteur vérifie, en plus de la checklist de la PR :

- chaque chemin d'erreur mène à `goto fin` dans `gerer_client` ;
- aucune taille n'est calculée sans borne (`size_t`, `ssize_t`, troncature `snprintf`) ;
- les données venant du client ne sont écrites dans le journal que via `journaliser()` ;
- les tests ajoutés échouent bien si on casse le code (essayer !).

## 8. Validation (définition de « terminé »)

Une tâche est terminée quand : le code compile sans avertissement, `make test-socle-rapide` passe (ainsi que `make unit` et `make test` dès qu'ils existent), la documentation est à jour (`docs/CONFORMITE.md`), la PR est approuvée et fusionnée.
