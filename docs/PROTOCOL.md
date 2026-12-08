# Protocole SOC-Collect v1 (thème A)

> Responsable : **Samy**. Source de vérité : sujet officiel, partie 1 (conventions communes et thème A).
> Les éléments marqués **[décision équipe]** ne sont pas imposés par le sujet ; ils sont documentés ici et testés.

## 1. Transport

| Élément | Valeur | Origine |
|---|---|---|
| Transport | TCP sur IPv4 | Sujet |
| Port par défaut | `7000`, modifiable : `./serveur <port> [max_clients]` | EX-01 |
| Encodage | texte ASCII, **une commande par ligne**, terminée par `\n` | Sujet |
| `\r` final | ignoré (`nc -C`, telnet) | Sujet |
| Taille max d'une ligne | `MAX_LIGNE = 256` octets, **`\n` compris** (donc 255 octets utiles) | Sujet |
| Séparateur | **un** espace entre les mots | Sujet |
| Mots-clés | en majuscules, sensibles à la casse (`stats` → inconnu) | Sujet |

TCP est un **flux** : une commande peut arriver en plusieurs morceaux, et plusieurs commandes peuvent arriver dans un seul `recv()`. Le serveur reconstitue les lignes (EX-06) ; voir les tests T4, C10 et C12.

## 2. Session

```text
client                                   serveur
  | ---------- connexion TCP ----------> |   (place réservée sinon BUSY)
  | <------- HELLO SOC-Collect v1 ------ |   bannière (EX-05)
  | ---- ALERT CRIT edr-07 Ransom... --> |
  | <------------- OK 1 ---------------- |
  | ---------------- QUIT -------------> |
  | <--------------- BYE --------------- |   puis fermeture
```

## 3. Commandes

### `ALERT <niveau> <source> <message>`

| Champ | Règle |
|---|---|
| `niveau` | `INFO`, `WARN` ou `CRIT`, exactement |
| `source` | 1 à 32 caractères parmi `A-Z a-z 0-9 - _` |
| `message` | **tout le reste de la ligne**, espaces compris (au moins 1 caractère) |

Réponse : `OK <id>`. L'identifiant est **séquentiel, global et unique** : il est attribué sous le même mutex que la mise à jour des compteurs, donc deux sondes simultanées n'obtiennent jamais le même id (test T7 : 400 alertes parallèles, 400 id distincts).

Chaque alerte acceptée est écrite dans `soc.log` : horodatage, id, niveau, source, `IP:port` de la sonde, message (neutralisé).

```text
2026-12-07T14:03:12 [CRIT] s=12 127.0.0.1:51368 ALERT id=1 source=edr-07 msg=Ransomware detecte
```

Une alerte refusée (erreur) **ne modifie aucun compteur**.

### `STATS`

```text
STATS total=<n> info=<n> warn=<n> crit=<n> actifs=<n>
```

`total`, `info`, `warn` et `crit` forment un **instantané cohérent** : ils sont copiés sous un seul verrou (`verrou_etat`), donc `total = info + warn + crit` à tout instant. `actifs` est le nombre de sessions ouvertes, **y compris celle qui demande STATS**, lu sous `verrou_clients`. Les deux verrous ne sont jamais pris ensemble (EX-14).

### `QUIT`

Réponse `BYE`, puis le serveur ferme la connexion.

### `LAST <k>` (bonus)

`1 ≤ k ≤ 10`. Le serveur renvoie les `k` dernières alertes conservées dans un tampon circulaire de 10 entrées, **de la plus ancienne à la plus récente**, une par ligne, puis `END` :

```text
#<id> <AAAA-MM-JJTHH:MM:SS> <NIVEAU> <source> <ip>:<port> <message>
...
END
```

S'il y a moins de `k` alertes, toutes celles disponibles sont renvoyées (éventuellement aucune : `END` seul). Les caractères de contrôle d'un message sont remplacés par `?` dans cette réponse **[décision équipe]** : une alerte ne peut pas piloter le terminal de l'analyste.

## 4. Réponses d'erreur

| Réponse | Cas | Origine |
|---|---|---|
| `ERR 400 UNKNOWN_CMD` | mot-clé inconnu, minuscules, ligne vide | Sujet ; ligne vide **[décision équipe]** |
| `ERR 400 BAD_LEVEL` | niveau autre que INFO/WARN/CRIT | Sujet |
| `ERR 400 MISSING_ARG` | niveau, source ou message absent (ou vide à cause d'un double espace) ; `LAST` sans k | Sujet |
| `ERR 400 BAD_SOURCE` | source vide de sens : > 32 caractères ou caractère interdit | **[décision équipe]** (EX-11 : erreur explicite) |
| `ERR 400 TOO_MANY_ARGS` | argument en trop : `STATS x`, `QUIT x`, `LAST 2 3` | **[décision équipe]** (EX-11 : « en trop ») |
| `ERR 400 BAD_ARG` | `k` de LAST non numérique, ≤ 0, > 10, débordement | **[décision équipe]** (EX-11 : « hors bornes ») |
| `ERR 400 BAD_CHAR` | la ligne contient un octet nul | **[décision équipe]** (menace « octet nul », 3.1) |
| `ERR 413 LINE_TOO_LONG` | ligne > 255 octets utiles ; les octets sont jetés jusqu'au prochain `\n`, la session continue ; au **3e** dépassement la connexion est fermée | EX-07 |
| `ERR 408 TIMEOUT` | aucune donnée pendant 60 s, puis fermeture | EX-10 |
| `BUSY` | serveur plein (MAX_CLIENTS) ou limite par IP (bonus) atteinte ; fermeture immédiate, aucun thread créé | EX-04 |
| `ERR 500 INTERNAL` | réponse qui ne tiendrait pas dans le tampon (ne doit pas arriver) | **[décision équipe]** |

Toutes les erreurs de protocole sont journalisées (`[WARN] ... PROTO ERR 400 <MOTIF> ligne=<ligne neutralisée>`).

## 5. Exemples testés (sortie réelle de `nc`)

```console
$ printf 'ALERT WARN ids-01 Scan de ports\nFOO\nSTATS\nLAST 2\nQUIT\nSTATS\n' | nc -N 127.0.0.1 7000
HELLO SOC-Collect v1
OK 1
ERR 400 UNKNOWN_CMD
STATS total=1 info=0 warn=1 crit=0 actifs=1
#1 2026-12-07T17:23:50 WARN ids-01 127.0.0.1:32792 Scan de ports
END
BYE
```

Le second `STATS`, envoyé après `QUIT`, n'est jamais traité : la session est fermée.

## 6. Limites exactes

| Ligne envoyée | Octets (avec fin de ligne) | Réponse |
|---|---|---|
| 255 caractères + `\n` | 256 | traitée |
| 256 caractères + `\n` | 257 | `ERR 413 LINE_TOO_LONG` |
| 254 caractères + `\r\n` | 256 | traitée (`\r` retiré) |

Vérifié par le test C09.
