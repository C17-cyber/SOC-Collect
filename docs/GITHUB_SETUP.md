# Configuration GitHub

> **Restructuration du 2026-12-08** : la version complète (PR #30) a été retirée au profit d'un socle collaboratif ; les tickets réels (#1 à #29) sur GitHub font foi, la section 7 ci-dessous est l'archive de leur préparation initiale.
>
> Responsable : **Marwan**. Mise à jour du 2026-12-08 : la description, les topics, les labels (section 4) et les jalons (section 5) ont été **créés** sur GitHub ; les tickets de la section 7 ont servi de base aux Issues réelles. Les permissions n'ont **pas** été modifiées.

## 1. Audit du dépôt (lecture seule, 2026-12-07)

| Élément | Constat |
|---|---|
| Compte authentifié (`gh`) | `C17-cyber` (scopes du jeton : `gist`, `read:org`, `repo`) |
| Dépôt | `C17-cyber/SOC-Collect`, **public**, compte **personnel** (pas une organisation) |
| Branche par défaut | `main` (1 commit : `28f70ca Initial commit`) |
| Branches distantes | `main`, `feature/marwan-network`, `feature/samy-protocol`, `feature/joseph-security` (toutes sur `28f70ca`) |
| Protection de `main` | active : 1 approbation requise, conversations résolues requises, force push et suppression interdits, **non appliquée aux administrateurs** |
| Rulesets | aucun |
| Collaborateurs | `C17-cyber` (admin), `FranckJoseph02` (write), `Scoofieeld` (write), `tfaouzi` (write) |
| Invitations en attente | aucune (toutes acceptées) |
| Issues / PR / jalons / workflows | aucun |
| Labels | labels par défaut de GitHub |

> [!IMPORTANT]
> **Correspondance confirmée par Marwan le 2026-12-08** : `Scoofieeld` = Samy, `FranckJoseph02` = Joseph, `tfaouzi` = l'enseignant (F. TCHENAR). L'enseignant dispose actuellement d'un accès **write** : aucune permission n'a été modifiée ; voir la section 2 pour les options.

> [!WARNING]
> **Le jeton `gh` n'a pas le scope `workflow`.** GitHub refusera le push de `.github/workflows/ci.yml` en HTTPS (« refusing to allow an OAuth App to create or update workflow ... without `workflow` scope »). Avant ce push, Marwan exécute lui-même :
> ```bash
> gh auth refresh -h github.com -s workflow
> ```

## 2. Permissions

| Personne | Souhaité | Situation | Action |
|---|---|---|---|
| Marwan (`C17-cyber`) | Owner / Admin | propriétaire | aucune |
| Samy (`Scoofieeld`) | Write | `write` | aucune |
| Joseph (`FranckJoseph02`) | Write | `write` | aucune |
| F. TCHENAR (`tfaouzi`) | **Read** | `write` | décision de Marwan, voir ci-dessous |

**Limite d'un dépôt personnel** : GitHub n'y propose que deux niveaux, *propriétaire* et *collaborateur* (accès en écriture). Un rôle **Read** est impossible pour un collaborateur d'un dépôt personnel. Trois options :

1. **Recommandée, gratuite** : le dépôt étant **public**, l'enseignant peut tout lire **sans être collaborateur**. Si `tfaouzi` est bien l'enseignant et qu'il n'a pas besoin d'écrire, retirer l'accès collaborateur (avec son accord) : *Settings → Collaborators and teams → Manage access → Remove*.
2. Le garder collaborateur : la protection de `main` empêche toute écriture directe sur `main` (sauf par l'administrateur) ; ses droits sur les autres branches restent ceux d'un collaborateur.
3. **Transférer le dépôt dans une organisation gratuite** (*Settings → General → Danger Zone → Transfer ownership*), où les rôles Read / Triage / Write / Maintain / Admin existent. Opération lourde (URL changée) : à décider en équipe.

Commandes de vérification (lecture seule) :

```bash
gh api repos/C17-cyber/SOC-Collect/collaborators --jq '.[] | "\(.login) \(.role_name)"'
gh api repos/C17-cyber/SOC-Collect/invitations --jq '.[].invitee.login'
gh api repos/C17-cyber/SOC-Collect/branches/main/protection
```

Commande de retrait (écriture, **à n'exécuter qu'après confirmation**) :

```bash
gh api -X DELETE repos/C17-cyber/SOC-Collect/collaborators/<login-verifie>
```

## 3. Protection de `main`

Déjà active (gratuit sur un dépôt public). Réglages recommandés : *Settings → Branches → Branch protection rules → main → Edit*.

| Réglage | Actuel | Recommandé |
|---|---|---|
| Require a pull request before merging | ✅ 1 approbation | garder |
| Require conversation resolution | ✅ | garder |
| Require status checks to pass | ❌ | ✅ après le 1er run de la CI : cocher `Compilation stricte + recette T1..T10 + Valgrind`, `ThreadSanitizer`, `AddressSanitizer + UBSan` |
| Do not allow bypassing (include administrators) | ❌ | au choix de Marwan : ✅ = lui aussi passe par une PR approuvée |
| Allow force pushes / deletions | ❌ | garder ❌ |

Règle d'équipe complémentaire (sans coût) : personne ne pousse sur `main`, même l'administrateur ; tout passe par une PR relue.

## 4. Labels

```bash
R=C17-cyber/SOC-Collect
gh label create network          -R $R -c B60205 -d "Sockets, threads, flux TCP"
gh label create backend          -R $R -c 5319E7 -d "Protocole metier et etat partage"
gh label create security         -R $R -c D93F0B -d "Durcissement, journal, menaces"
gh label create testing          -R $R -c 0E8A16 -d "Recette, Valgrind, TSan"
gh label create architecture     -R $R -c 1D76DB -d "Modules, interfaces, Makefile"
gh label create priority:critical -R $R -c 000000 -d "Bloquant pour la note"
gh label create priority:high    -R $R -c B60205
gh label create priority:medium  -R $R -c FBCA04
gh label create priority:low     -R $R -c C2E0C6
gh label create bonus            -R $R -c F9D0C4 -d "Bonus (+1 max)"
# bug, documentation et enhancement existent deja.
```

## 5. Jalons (milestones)

```bash
R=C17-cyber/SOC-Collect
for t in "J0 — Lancement" "J1 — Socle réseau" "J2 — Concurrence" \
         "J3 — Protocole métier" "J4 — Durcissement et recette" "J5 — Synthèse SI"; do
  gh api repos/$R/milestones -f title="$t"
done
```

## 6. Project Kanban

*Profil → Projects → New project → Board*, nommé « SOC-Collect », colonnes : **Backlog → To Do → In Progress → In Review → Testing → Done**. Lier le dépôt (*Project → Settings → Manage access* puis ajouter les issues). Automatisations intégrées gratuites : *Item closed → Done*, *Pull request merged → Done*.

La commande `gh project create` exige le scope `project` (`gh auth refresh -s project`).

## 7. Tickets préparés (21)

Format : **titre** · responsable · branche · jalon · priorité · labels. Pour les créer : `gh issue create -R C17-cyber/SOC-Collect --title "..." --body-file ... --label ... --milestone ... --assignee <login>`.

<details>
<summary><b>#1 — Initialisation et architecture</b> · Marwan · J0 · critical</summary>

- **Description** : arborescence du sujet (2.1), `commun.h`, en-têtes avec le contrat d'interface, Makefile `all/clean/tsan`, `.gitignore`, `.gitattributes`.
- **Branche** : `feature/marwan-network` · **Fichiers** : `commun.h`, `*.h`, `Makefile`
- **Exigences** : 2.1, C0, C1 (barème)
- **Checklist** : [ ] squelette compile [ ] signatures du sujet respectées [ ] `traiter_commande` figée
- **Acceptation** : `make` sans avertissement ; contrat relu par Samy et Joseph
- **Dépendances** : aucune · **Labels** : `architecture`, `priority:critical`
</details>

<details>
<summary><b>#2 — Serveur TCP : socket d'écoute et arguments</b> · Marwan · J1 · critical</summary>

- **Description** : `./serveur [port] [max_clients]`, `strtol` contrôlé, `SO_REUSEADDR`, `bind`, `listen(16)`, `perror` + sortie propre.
- **Fichiers** : `serveur.c` · **Exigences** : EX-01, EX-02, EX-05
- **Checklist** : [ ] port 1024–65535 [ ] chaque appel testé [ ] bannière
- **Acceptation** : T1 PASS, C18 PASS · **Dépendances** : #1 · **Labels** : `network`
</details>

<details>
<summary><b>#3 — Multithreading : un thread par client</b> · Marwan · J2 · critical</summary>

- **Description** : contexte `malloc`, `pthread_create` + `pthread_detach`, gestion de l'échec de création.
- **Fichiers** : `serveur.c` · **Exigences** : EX-03
- **Checklist** : [ ] jamais `&fd` [ ] libération par le thread [ ] échec `pthread_create` géré
- **Acceptation** : T10 Valgrind 0 octet perdu · **Dépendances** : #2 · **Labels** : `network`
</details>

<details>
<summary><b>#4 — Gestion des connexions : MAX_CLIENTS et BUSY</b> · Marwan · J2 · critical</summary>

- **Description** : check-then-act atomique, `BUSY\n`, fermeture, journalisation du refus, décrément unique.
- **Fichiers** : `serveur.c`, `etat.c` (places) · **Exigences** : EX-04, EX-12
- **Checklist** : [ ] test + incrément même section critique [ ] aucun thread pour un refus [ ] point de sortie unique
- **Acceptation** : T6 PASS (2 BUSY, 5 threads) · **Dépendances** : #3, #12 · **Labels** : `network`, `security`
</details>

<details>
<summary><b>#5 — Flux TCP : lire_ligne / envoyer_tout / repondre</b> · Marwan · J1 · critical</summary>

- **Description** : reconstitution des lignes, octets conservés, CRLF, envoi complet, `vsnprintf` + contrôle de troncature.
- **Fichiers** : `net_util.c/.h` · **Exigences** : EX-06, EX-08
- **Acceptation** : T4, C10, C12 PASS · **Dépendances** : #1 · **Labels** : `network`
</details>

<details>
<summary><b>#6 — Durcissement réseau : ligne trop longue, SIGPIPE, inactivité</b> · Marwan · J4 · high</summary>

- **Description** : `ERR 413` + resynchronisation + fermeture au 3e ; `SIG_IGN` + `MSG_NOSIGNAL` ; `SO_RCVTIMEO` 60 s + `ERR 408`.
- **Fichiers** : `net_util.c`, `serveur.c` · **Exigences** : EX-07, EX-09, EX-10
- **Acceptation** : T5, T8, T9, C13, C14, C16 PASS · **Dépendances** : #5 · **Labels** : `network`, `security`
</details>

<details>
<summary><b>#7 — Protocole ALERT</b> · Samy · J3 · critical</summary>

- **Description** : niveaux, source 1–32 car., message = reste de la ligne, `OK <id>`, erreurs `BAD_LEVEL`, `MISSING_ARG`, `BAD_SOURCE`.
- **Branche** : `feature/samy-protocol` · **Fichiers** : `protocole.c` · **Exigences** : thème A, EX-11
- **Acceptation** : `make unit`, T2, C02–C06 PASS · **Dépendances** : #10 · **Labels** : `backend`
</details>

<details>
<summary><b>#8 — Protocole STATS</b> · Samy · J3 · high</summary>

- **Description** : `STATS total= info= warn= crit= actifs=`, instantané cohérent.
- **Fichiers** : `protocole.c`, `etat.c` · **Acceptation** : T3, T7 (+400) · **Dépendances** : #10 · **Labels** : `backend`
</details>

<details>
<summary><b>#9 — Protocole QUIT et commande inconnue</b> · Samy · J1 · high</summary>

- **Description** : `BYE` + fermeture ; `ERR 400 UNKNOWN_CMD` sans fermer ; `TOO_MANY_ARGS`.
- **Fichiers** : `protocole.c` · **Acceptation** : T3, C01, C05 · **Labels** : `backend`
</details>

<details>
<summary><b>#10 — État partagé</b> · Samy · J2 · critical</summary>

- **Description** : variables `static`, fonctions d'accès, id séquentiel global.
- **Fichiers** : `etat.c/.h` · **Exigences** : EX-13 · **Acceptation** : T7 : 400 id distincts · **Labels** : `backend`
</details>

<details>
<summary><b>#11 — Mutex et ordre des verrous</b> · Samy · J3 · critical</summary>

- **Description** : un verrou à la fois ; ordre global en tête de `etat.h` ; aucun appel bloquant sous verrou.
- **Fichiers** : `etat.h`, `etat.c` · **Exigences** : EX-13, EX-14 · **Acceptation** : TSan 0 rapport · **Labels** : `backend`, `security`
</details>

<details>
<summary><b>#12 — Journalisation thread-safe et neutralisée</b> · Joseph · J2 · critical</summary>

- **Description** : fichier + stderr, mutex dédié, `localtime_r`, `\xNN`, politique d'échec d'écriture.
- **Branche** : `feature/joseph-security` · **Fichiers** : `journal.c/.h` · **Exigences** : EX-15
- **Acceptation** : C15 PASS, aucune ligne entrelacée en T7 · **Labels** : `security`
</details>

<details>
<summary><b>#13 — Client TCP interactif</b> · Joseph · J1 · high</summary>

- **Description** : `./client <ip> <port>`, bannière, stdin → `envoyer_tout`, affichage, BUSY (code 2), fermeture serveur.
- **Fichiers** : `client.c` · **Exigences** : EX-16 · **Acceptation** : T6 (client BUSY), C19 · **Labels** : `network`, `testing`
</details>

<details>
<summary><b>#14 — Mode fragmenté</b> · Joseph · J1 · high</summary>

- **Description** : `-frag <n>`, morceaux de n octets, 100 ms entre deux.
- **Fichiers** : `client.c` · **Exigences** : EX-17 · **Acceptation** : C11 PASS · **Labels** : `testing`
</details>

<details>
<summary><b>#15 — Recette automatisée</b> · Joseph · J4 · critical</summary>

- **Description** : `tests/scenario.sh` T1..T10 + compléments, sortie `tests/resultats.txt`, exécutable tel quel.
- **Fichiers** : `tests/scenario.sh` · **Exigences** : 2.4, C4 (barème)
- **Acceptation** : `make test` : 0 FAIL · **Dépendances** : #2–#14 · **Labels** : `testing`
</details>

<details>
<summary><b>#16 — Audit Valgrind</b> · Joseph · J4 · high</summary>

- **Description** : T10 : 20 connexions dont BUSY, erreurs, coupures ; arrêt propre ; `tests/valgrind.txt`.
- **Acceptation** : 0 octet perdu, 3 descripteurs standard à la sortie · **Dépendances** : #15, #20 (SIGINT) · **Labels** : `testing`, `security`
</details>

<details>
<summary><b>#17 — Audit ThreadSanitizer</b> · Joseph · J4 · high</summary>

- **Description** : `make tsan`, `tests/tsan.sh`, contournement ASLR documenté, `tests/tsan.txt`.
- **Acceptation** : 0 rapport TSan · **Labels** : `testing`, `security`
</details>

<details>
<summary><b>#18 — Mesures de capacité</b> · Marwan · J5 · high</summary>

- **Description** : 4 / 50 / 200 clients : threads, RSS, VSZ, BUSY, temps de réponse ; comparaison 8 Mio/thread.
- **Fichiers** : `tests/capacite.sh`, `tests/capacite.txt` · **Exigences** : 3.2 · **Labels** : `documentation`
</details>

<details>
<summary><b>#19 — Rapport</b> · tous · J5 · critical</summary>

- **Description** : `RAPPORT.md` : protocole, menaces + preuves, 3 questions, mesures, registre des risques, note DSI d'une page.
- **Exigences** : 3.1, 3.2, C5 · **Acceptation** : relu par les trois membres · **Labels** : `documentation`
</details>

<details>
<summary><b>#20 — Bonus : LAST, SIGINT, limite par IP</b> · Samy (LAST), Marwan (SIGINT, IP), Joseph (tests) · J5 · low</summary>

- **Acceptation** : B1, B2, B3 PASS, aucune régression · **Labels** : `bonus`
</details>

<details>
<summary><b>#21 — Livraison finale</b> · Marwan · Remise · critical</summary>

- **Description** : CI verte, PR fusionnées, tag/release `v1.0`, archive si demandée, démonstration de 2 tests tirés au sort.
- **Checklist** : [ ] `make clean && make` sur une machine propre [ ] preuves à jour [ ] README à jour
- **Dépendances** : tout · **Labels** : `priority:critical`
</details>

## 8. Commandes par membre (à exécuter par chacun)

```bash
# Une seule fois
git clone https://github.com/C17-cyber/SOC-Collect.git && cd SOC-Collect
git config user.name "Prénom Nom" && git config user.email "<email du compte GitHub>"

# Travail
git switch feature/<moi>-<sujet>          # branche déjà créée sur GitHub
git fetch origin && git merge origin/main     # jamais de rebase ni de force push sur une branche publiée
# ... modifier, make, make test-socle-rapide (+ make unit, make test quand ils existent) ...
git add <mes fichiers>
git commit -m "feat(...): ..."
git push -u origin feature/<moi>-<sujet>
gh pr create --base main --fill            # puis demander une relecture
```
