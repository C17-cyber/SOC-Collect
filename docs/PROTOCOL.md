# Protocole SOC-Collect v1 (thème A)

> Responsable : **Samy**. Source de vérité : sujet officiel, partie 1 (conventions communes et thème A).
> Les sections 1, 2 et 4.1 décrivent ce que le **socle réseau** fait déjà. Les sections 3 et 4.2 décrivent le protocole métier **implémenté et testé** (`protocole.c`, `etat.c`).

## 1. Transport (socle, disponible)

| Élément | Valeur | Origine |
|---|---|---|
| Transport | TCP sur IPv4 | Sujet |
| Port par défaut | `7000`, modifiable : `./serveur [port] [max_clients] [max_par_ip]` | EX-01 |
| Encodage | texte ASCII, **une commande par ligne**, terminée par `\n` | Sujet |
| `\r` final | retiré par le socle avant `traiter_commande()` | Sujet |
| Taille max d'une ligne | `MAX_LIGNE = 256` octets, `\n` compris (255 octets utiles) | Sujet |
| Séparateur | **un** espace entre les mots | Sujet |
| Mots-clés | en majuscules, sensibles à la casse | Sujet |

TCP est un **flux** : une commande peut arriver en plusieurs morceaux, et plusieurs commandes dans un seul `recv()`. Le socle reconstitue les lignes (EX-06, test R04).

## 2. Session (socle, disponible)

```text
client                                   serveur
  | ---------- connexion TCP ----------> |   place réservée, sinon BUSY puis fermeture
  | <------- HELLO SOC-Collect v1 ------ |   bannière (EX-05)
  | ------------ <commande> -----------> |   traiter_commande() (Samy)
  | <------------ <réponse> ------------ |   envoyer_tout()
```

## 3. Commandes métier (implémentées dans `protocole.c`)

Analyse sans `strtok` ni `atoi` (EX-11) : le mot-clé va jusqu'au premier espace (`strcspn`), les arguments sont séparés par **un seul** espace ; un champ vide (espace doublé, espace final) compte comme absent. Mots-clés sensibles à la casse.

| Commande | Réponse | Erreurs (session maintenue) | Testé par |
|---|---|---|---|
| `ALERT <INFO\|WARN\|CRIT> <source> <message>` | `OK <id>` — id séquentiel global à partir de 1, unique même pour des sondes simultanées ; alerte écrite dans `soc.log` | `MISSING_ARG` (niveau, source ou message absent ou vide), `BAD_LEVEL`, `BAD_SOURCE` | P01–P04, P11, P12, T2, T7, M1 |
| `STATS` | `STATS total=<n> info=<n> warn=<n> crit=<n> actifs=<n>` | `TOO_MANY_ARGS` | P05, P13, T2–T6 |
| `QUIT` | `BYE`, puis fermeture | `TOO_MANY_ARGS` (la session continue) | P06 |
| `LAST <k>` (bonus, `1 <= k <= 10`) | les `min(k, n)` dernières alertes, de la plus ancienne à la plus récente, une par ligne : `<id> <NIVEAU> <source> <message>`, puis `END` | `MISSING_ARG`, `TOO_MANY_ARGS`, `BAD_ARG` (non numérique, négatif, 0, > 10, `+3`, `3abc`, dépassement) | P00, P07, P08, P13 |
| commande inconnue (dont ligne vide, minuscules) | `ERR 400 UNKNOWN_CMD` | — | P09, T3 |

Règles de contenu :

- **source** : 1 à 32 caractères `[A-Za-z0-9_-]` (test ASCII explicite, indépendant de la locale) ;
- **message** : tout le reste de la ligne après la source, espaces compris, au moins un octet ; sa longueur est bornée par la ligne (255 octets utiles) ;
- **niveau** : exactement `INFO`, `WARN` ou `CRIT`.

Une commande invalide ne modifie **aucun** compteur (P02, P09) : la validation est complète avant l'appel à `etat_enregistrer_alerte()`.

Journal (EX-15, sujet thème A) : chaque alerte acceptée donne une ligne `… [<NIVEAU>] s=<session> <ip>:<port> ALERT id=<id> niveau=<NIVEAU> source=<source> message=<message>` (message neutralisé par `journaliser()`) ; chaque erreur du protocole donne `… [WARN] … PROTO ERR 400 <MOTIF>`, sans le contenu reçu. Le journal est écrit **après** la libération du verrou de l'état : sous forte concurrence, l'ordre des lignes peut différer légèrement de l'ordre des identifiants ; l'identifiant fait foi.

`LAST` rend en `?` les octets de contrôle d'un message (ESC, DEL…) : aucune séquence ne part vers le terminal d'un analyste. Taille maximale d'une réponse `LAST 10` : 3 154 octets, inférieure à `TAILLE_REPONSE` (4 096) ; une troncature, impossible en pratique, donnerait `ERR 500 INTERNAL` plutôt qu'une réponse coupée (P10).

`STATS` : les compteurs sont copiés sous **un seul** verrou (`verrou_etat`), donc `total = info + warn + crit` dans toute réponse, même pendant des écritures simultanées (P13). `actifs` est lu ensuite, sous `verrou_clients`, par `serveur_clients_actifs()` : c'est un instantané pris un instant plus tard, jamais incohérent en lui-même.

## 4. Réponses d'erreur

### 4.1 Produites par le socle (disponible)

| Réponse | Cas | Origine |
|---|---|---|
| `BUSY` | serveur plein ou limite par IP atteinte ; fermeture immédiate, aucun thread | EX-04 |
| `ERR 413 LINE_TOO_LONG` | ligne > 255 octets utiles ; octets jetés jusqu'au `\n` suivant ; fermeture au 3e dépassement | EX-07 |
| `ERR 408 TIMEOUT` | aucune donnée pendant 60 s, puis fermeture | EX-10 |
| `ERR 400 BAD_CHAR` | la ligne contient un octet nul (non transmise au protocole) | menace « octet nul », 3.1 |

### 4.2 Produites par le protocole (`protocole.c`)

| Réponse | Cas |
|---|---|
| `ERR 400 UNKNOWN_CMD` | mot-clé inconnu, mauvaise casse, ligne vide (imposé par le sujet) |
| `ERR 400 MISSING_ARG` | argument obligatoire absent ou vide (imposé par le sujet pour `ALERT`) |
| `ERR 400 BAD_LEVEL` | niveau autre que `INFO`, `WARN`, `CRIT` (imposé par le sujet) |
| `ERR 400 BAD_SOURCE` | source vide, de plus de 32 caractères ou hors `[A-Za-z0-9_-]` |
| `ERR 400 TOO_MANY_ARGS` | argument en trop après `STATS`, `QUIT` ou `LAST <k>` |
| `ERR 400 BAD_ARG` | `k` de `LAST` non numérique, négatif, nul, supérieur à 10 ou hors des bornes d'un `long` |
| `ERR 500 INTERNAL` | réponse qui ne tiendrait pas dans le tampon (impossible avec `TAILLE_REPONSE`, prouvé par P10 avec un tampon réduit) |

Le stub `ERR 501 NOT_IMPLEMENTED` n'est plus utilisé : `stubs/` a été retiré (voir [INTEGRATION.md](INTEGRATION.md)).

## 5. Limites exactes (socle)

| Ligne envoyée | Octets (avec fin de ligne) | Résultat |
|---|---|---|
| 255 caractères + `\n` | 256 | transmise à `traiter_commande()` |
| 256 caractères + `\n` | 257 | `ERR 413 LINE_TOO_LONG` |
| 254 caractères + `\r\n` | 256 | transmise (`\r` retiré) |
