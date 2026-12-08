# Protocole SOC-Collect v1 (thème A)

> Responsable : **Samy**. Source de vérité : sujet officiel, partie 1 (conventions communes et thème A).
> Les sections 1, 2 et 4.1 décrivent ce que le **socle réseau** fait déjà. Les sections 3 et 4.2 donnent les **exigences** du sujet pour les commandes métier : les formats exacts des réponses et des codes d'erreur sont **à fixer par Samy** et à documenter ici quand ils sont implémentés et testés.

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

## 3. Commandes métier — exigences du sujet (Samy, à implémenter)

| Commande | Exigence du sujet | Format de réponse final | Testé par |
|---|---|---|---|
| `ALERT <INFO\|WARN\|CRIT> <source> <message>` | réponse `OK <id>` ; id séquentiel global unique, même pour des sondes simultanées ; alerte écrite dans `soc.log` (horodatage, id, niveau, source, IP:port, message) | `OK <id>` | T2, T7 |
| `STATS` | compteurs par niveau | à fixer | T3, T7 |
| `QUIT` | `BYE` puis fermeture | `BYE` | checkpoint C1 |
| `LAST <k>` (bonus) | les `k` dernières alertes | à fixer | bonus |
| commande inconnue | `ERR 400 UNKNOWN_CMD`, session maintenue | `ERR 400 UNKNOWN_CMD` | T3 |
| argument manquant, en trop, hors bornes, non numérique, négatif | erreur explicite (EX-11) | à fixer | tests de Samy et Joseph |

Le champ « sessions actives » éventuel de `STATS` s'obtient avec `serveur_clients_actifs()` (`commun.h`).

## 4. Réponses d'erreur

### 4.1 Produites par le socle (disponible)

| Réponse | Cas | Origine |
|---|---|---|
| `BUSY` | serveur plein ou limite par IP atteinte ; fermeture immédiate, aucun thread | EX-04 |
| `ERR 413 LINE_TOO_LONG` | ligne > 255 octets utiles ; octets jetés jusqu'au `\n` suivant ; fermeture au 3e dépassement | EX-07 |
| `ERR 408 TIMEOUT` | aucune donnée pendant 60 s, puis fermeture | EX-10 |
| `ERR 400 BAD_CHAR` | la ligne contient un octet nul (non transmise au protocole) | menace « octet nul », 3.1 |
| `ERR 501 NOT_IMPLEMENTED` | **temporaire** : réponse du stub tant que `protocole.c` n'existe pas | stub |

### 4.2 Produites par le protocole (Samy, à fixer)

| Réponse | Cas |
|---|---|
| `ERR 400 UNKNOWN_CMD` | imposé par le sujet |
| ✍️ | ✍️ |

## 5. Limites exactes (socle)

| Ligne envoyée | Octets (avec fin de ligne) | Résultat |
|---|---|---|
| 255 caractères + `\n` | 256 | transmise à `traiter_commande()` |
| 256 caractères + `\n` | 257 | `ERR 413 LINE_TOO_LONG` |
| 254 caractères + `\r\n` | 256 | transmise (`\r` retiré) |
