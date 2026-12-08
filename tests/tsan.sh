#!/usr/bin/env bash
# =============================================================================
#  tests/tsan.sh — Recette complète sur le serveur compilé avec ThreadSanitizer
#  Responsable : Joseph (QA) — lancé par `make test-tsan`
#
#  Rejoue tests/scenario.sh (sans T8 ni Valgrind) avec ./serveur_tsan, puis
#  recherche les rapports "WARNING: ThreadSanitizer" (data race, lock-order
#  inversion = risque d'interblocage, etc.).
#
#  Limite honnête : TSan ne voit que les entrelacements réellement exécutés.
#  Zéro rapport sur ces scénarios n'est pas une preuve d'absence de course ;
#  c'est un indice fort, complété par la relecture (un seul verrou à la fois).
# =============================================================================
set -u
RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$RACINE/serveur_tsan"
[ -x "$BIN" ] || { echo "serveur_tsan absent : lancer make tsan" >&2; exit 2; }

DOSSIER="$(mktemp -d "${TMPDIR:-/tmp}/soc-collect-tsan.XXXXXX")"
trap 'rm -rf "$DOSSIER"' EXIT

# Noyaux récents (vm.mmap_rnd_bits=32) : le TSan de GCC 13 échoue avec
# "unexpected memory mapping". Contournement standard : désactiver l'ASLR
# pour ce processus uniquement (setarch -R). En CI : sysctl vm.mmap_rnd_bits=28.
LANCEUR="$DOSSIER/serveur_tsan.sh"
if setarch "$(uname -m)" -R true 2>/dev/null; then
    printf '#!/bin/sh\nexec setarch "%s" -R "%s" "$@"\n' "$(uname -m)" "$BIN" >"$LANCEUR"
    MODE="setarch -R (ASLR desactivee pour le serveur)"
else
    printf '#!/bin/sh\nexec "%s" "$@"\n' "$BIN" >"$LANCEUR"
    MODE="lancement direct"
fi
chmod +x "$LANCEUR"

export TSAN_OPTIONS="halt_on_error=0 second_deadlock_stack=1 exitcode=66 log_path=$DOSSIER/rapport"

echo "# ThreadSanitizer - recette SOC-Collect (generee par tests/tsan.sh)"
echo "# Date        : $(date '+%Y-%m-%dT%H:%M:%S')"
echo "# Systeme     : $(uname -srm) ; vm.mmap_rnd_bits=$(cat /proc/sys/vm/mmap_rnd_bits 2>/dev/null || echo ?)"
echo "# Compilateur : $(gcc --version | head -n 1)"
echo "# Binaire     : serveur_tsan (-fsanitize=thread -O1 -g) ; mode : $MODE"
echo "# TSAN_OPTIONS: halt_on_error=0 second_deadlock_stack=1 exitcode=66"
echo

# Le runtime TSan ajoute un thread de service : T6 compte 1 thread de plus.
SERVEUR="$LANCEUR" THREADS_EXTRA=1 PORT="${PORT:-7400}" \
    bash "$RACINE/tests/scenario.sh" --rapide --sans-valgrind
RC_SCENARIO=$?

echo
echo "========================================================================"
NB_RAPPORTS=$(cat "$DOSSIER"/rapport* 2>/dev/null | grep -c 'WARNING: ThreadSanitizer')
if [ "$NB_RAPPORTS" -eq 0 ]; then
    echo "ThreadSanitizer : 0 rapport (aucune data race ni inversion d'ordre de verrous"
    echo "detectee sur les scenarios executes, dont T7 : 4 x 100 ALERT simultanees)."
else
    echo "ThreadSanitizer : $NB_RAPPORTS rapport(s) :"
    cat "$DOSSIER"/rapport*
fi
echo "Recette sous TSan : code $RC_SCENARIO (0 = aucun FAIL)"

[ "$NB_RAPPORTS" -eq 0 ] && [ "$RC_SCENARIO" -eq 0 ]
