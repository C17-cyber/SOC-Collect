#!/usr/bin/env bash
# =============================================================================
#  tests/contre_experience_sigpipe.sh — Preuve de l'utilité de EX-09
#  Responsable : Joseph (QA) — sortie : tests/sigpipe.txt
#
#  Compile, dans un dossier TEMPORAIRE, une copie du serveur dont les deux
#  protections SIGPIPE sont retirées (MSG_NOSIGNAL et SIG_IGN), puis rejoue le
#  test C16 sur cette copie et sur le serveur du dépôt. Le dépôt n'est jamais
#  modifié.
# =============================================================================
set -u
RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
COPIE="$(mktemp -d "${TMPDIR:-/tmp}/soc-collect-sigpipe.XXXXXX")"
trap 'rm -rf "$COPIE"' EXIT

cp "$RACINE"/*.c "$RACINE"/*.h "$RACINE"/Makefile "$COPIE"/
mkdir -p "$COPIE/tests" && cp "$RACINE"/tests/scenario.sh "$COPIE/tests/"
sed -i 's/#define DRAPEAUX_ENVOI MSG_NOSIGNAL/#define DRAPEAUX_ENVOI 0/' "$COPIE/net_util.c"
sed -i 's/sa.sa_handler = SIG_IGN;/sa.sa_handler = SIG_DFL;/' "$COPIE/serveur.c"

echo "# Contre-experience SIGPIPE (generee par tests/contre_experience_sigpipe.sh)"
echo "# Date : $(date '+%Y-%m-%dT%H:%M:%S') ; $(uname -srm)"
echo
echo "## 1. Copie SANS protection (MSG_NOSIGNAL -> 0, SIG_IGN -> SIG_DFL)"
grep -n 'DRAPEAUX_ENVOI 0$\|SIG_DFL' "$COPIE/net_util.c" "$COPIE/serveur.c" | sed "s|$COPIE/||"
make -s -C "$COPIE" serveur client >/dev/null
PORT=7700 bash "$COPIE/tests/scenario.sh" --seulement C16 | grep -E 'Obtenu|Resultat'
echo
echo "## 2. Serveur du depot (protections EX-09 actives)"
make -s -C "$RACINE" serveur client >/dev/null
PORT=7710 bash "$RACINE/tests/scenario.sh" --seulement C16 | grep -E 'Obtenu|Resultat'
echo
echo "Lecture : sans protection, le premier send() en EPIPE leve SIGPIPE, dont"
echo "l'action par defaut termine TOUT le processus (toutes les sondes perdues),"
echo "sans meme une ligne de journal. Avec la protection, send() renvoie -1/EPIPE,"
echo "seule la session fautive est fermee."
