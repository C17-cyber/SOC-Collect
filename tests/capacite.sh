#!/usr/bin/env bash
# =============================================================================
#  tests/capacite.sh — Mesures de capacité (partie 3.2 du sujet)
#  Responsable : Marwan — lancé par `make capacite` (sortie : tests/capacite.txt)
#
#  Pour max_clients = 4, 50, 200 : on remplit toutes les places, on relève
#  threads (nlwp), RSS et VSZ du processus, puis on mesure le temps de réponse
#  d'une commande simple (STATS) dans la dernière place, et on tente 2
#  connexions de plus (refus BUSY attendus).
#  Le temps mesuré est l'aller-retour réseau d'une ligne : avec le stub du
#  protocole, la réponse est « ERR 501 NOT_IMPLEMENTED » (le script l'indique).
#  Uniquement en local (127.0.0.1), sur un serveur lancé par ce script.
# =============================================================================
set -u
RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SERVEUR="${SERVEUR:-$RACINE/serveur}"
PORT="${PORT:-7600}"
HOTE=127.0.0.1
PALIERS="${PALIERS:-4 50 200}"
MESURES_STATS=50                 # nombre de STATS chronométrés par palier

[ -x "$SERVEUR" ] || { echo "Lancer make d'abord" >&2; exit 2; }
if nc -h 2>&1 | grep -q -- '-N'; then NC_FIN=(-N); else NC_FIN=(-q 1); fi

TRAVAIL="$(mktemp -d "${TMPDIR:-/tmp}/soc-collect-capacite.XXXXXX")"
trap 'pkill -P $$ 2>/dev/null; rm -rf "$TRAVAIL"' EXIT

PILE_KO=$(ulimit -s)
echo "# Mesures de capacite SOC-Collect (generees par tests/capacite.sh)"
echo "# Date    : $(date '+%Y-%m-%dT%H:%M:%S')"
echo "# Systeme : $(uname -srm) ; $(nproc) CPU ; $(awk '/MemTotal/ {printf "%.1f Gio RAM", $2/1048576}' /proc/meminfo)"
echo "# Protocole : $( [ -f "$RACINE/protocole.c" ] && echo "reel (STATS)" || echo "STUB (reponse ERR 501)" )"
echo "# Pile par thread (ulimit -s, utilisee par glibc pour pthread) : ${PILE_KO} Kio"
echo

printf '| max_clients | Sessions ouvertes | Threads (nlwp) | RSS (Mio) | VSZ (Mio) | VSZ theorique threads x %s Mio | Refus BUSY (sur 2 tentatives) | STATS aller-retour : moyenne / max (ms) |\n' "$((PILE_KO / 1024))"
printf '|---|---|---|---|---|---|---|---|\n'

mesurer_palier() {
    local max="$1"
    local dir="$TRAVAIL/p$max"; mkdir -p "$dir"
    ( cd "$dir" && exec "$SERVEUR" "$PORT" "$max" ) </dev/null >/dev/null 2>"$dir/stderr.log" &
    local pid=$!
    for _ in $(seq 1 100); do grep -q ' START ' "$dir/stderr.log" 2>/dev/null && break; sleep 0.1; done

    # Référence : serveur au repos.
    read -r rss0 vsz0 <<<"$(ps -o rss=,vsz= -p "$pid")"

    # max - 1 sessions muettes (elles gardent leur place 30 s).
    local i
    for i in $(seq 1 $((max - 1))); do
        sleep 30 | nc "${NC_FIN[@]}" "$HOTE" "$PORT" >/dev/null 2>&1 &
    done
    for _ in $(seq 1 200); do
        [ "$(grep -c ' CONNECT$' "$dir/stderr.log")" -ge $((max - 1)) ] && break
        sleep 0.1
    done

    # Dernière place : session chronométrée (bash /dev/tcp, pas de processus
    # créé par mesure, pour ne mesurer que le serveur).
    exec 3<>"/dev/tcp/$HOTE/$PORT"
    local banniere; read -r banniere <&3
    local total=0 pire=0 t0 t1 dt ligne
    for i in $(seq 1 "$MESURES_STATS"); do
        # $EPOCHREALTIME (bash >= 5) : horloge lue sans créer de processus,
        # pour ne pas mesurer le coût d'un fork de date.
        t0=${EPOCHREALTIME/[.,]/}
        printf 'STATS\n' >&3
        read -r ligne <&3
        t1=${EPOCHREALTIME/[.,]/}
        dt=$((t1 - t0))                     # microsecondes
        total=$((total + dt))
        [ "$dt" -gt "$pire" ] && pire=$dt
    done
    local moy=$((total / MESURES_STATS))

    # Serveur plein : relevé ressources puis 2 tentatives supplémentaires.
    local nlwp rss vsz
    read -r nlwp rss vsz <<<"$(ps -o nlwp=,rss=,vsz= -p "$pid")"
    local busy=0
    for i in 1 2; do
        printf '' | timeout 5 nc "${NC_FIN[@]}" "$HOTE" "$PORT" | grep -q '^BUSY' && busy=$((busy + 1))
    done
    local actifs; actifs=$(grep -c ' CONNECT$' "$dir/stderr.log")

    printf '| %s | %s | %s | %s | %s | %s | %s | %d.%03d / %d.%03d |\n' \
        "$max" "$actifs" "$nlwp" \
        "$(awk -v k="$rss" 'BEGIN{printf "%.1f", k/1024}')" \
        "$(awk -v k="$vsz" 'BEGIN{printf "%.1f", k/1024}')" \
        "$(( (nlwp - 1) * PILE_KO / 1024 ))" \
        "$busy" $((moy / 1000)) $((moy % 1000)) $((pire / 1000)) $((pire % 1000))
    echo "$max $rss0 $vsz0" >>"$TRAVAIL/repos"

    exec 3>&-
    pkill -P $$ -x sleep 2>/dev/null
    kill -INT "$pid"; wait "$pid" 2>/dev/null
}

for max in $PALIERS; do
    mesurer_palier "$max"
    PORT=$((PORT + 1))
done

echo
echo "Serveur au repos (0 client) : RSS $(awk 'NR==1{printf "%.1f", $2/1024}' "$TRAVAIL/repos") Mio, VSZ $(awk 'NR==1{printf "%.1f", $3/1024}' "$TRAVAIL/repos") Mio."
echo "VSZ theorique = (threads - 1) x pile par defaut : seul l'espace d'adressage est reserve ;"
echo "la RSS ne compte que les pages reellement touchees (quelques Kio de pile par thread)."
