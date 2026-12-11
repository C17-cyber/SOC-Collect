#!/usr/bin/env bash
# =============================================================================
#  tests/scenario.sh — Recette officielle T1..T10 (sujet, 2.4) + robustesse
#  Responsable : Joseph — lancé par `make test` (sortie : tests/resultats.txt)
#
#  T1..T10 : tableau 2.4 du sujet. Tests supplémentaires :
#    S1..S4 : journal (format, permissions, falsification, sanitizers) ;
#    M1     : entrées malformées (grille 3.1) ;
#    C1..C4 : client C (EX-16, EX-17).
#  Un test qui dépend d'un module absent (protocole.c de Samy) est affiché
#  SKIP avec sa raison, jamais PASS.
#
#  Preuves écrites par une recette complète (ni --rapide ni --seulement) :
#  tests/extrait_soc.log (journal des serveurs principal et saturé, >= 30
#  lignes) ; tests/valgrind.txt (T10) dès que T10 est exécuté.
#
#  Usage : bash tests/scenario.sh [--rapide] [--sans-valgrind] [--seulement ID]
#    --rapide         saute T8 (inactivité, 60 s) : résultat SKIP
#    --sans-valgrind  saute T10 (Valgrind)        : résultat SKIP
#  Variables : SERVEUR (défaut ./serveur), CLIENT (défaut ./client),
#  PORT (défaut 7600, utilise PORT..PORT+9).
#  Ne lancer que sur 127.0.0.1 : le script démarre ses propres serveurs.
# =============================================================================
set -u
export LC_ALL=C              # classes de caractères et tri prévisibles

RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SERVEUR="${SERVEUR:-$RACINE/serveur}"
CLIENT="${CLIENT:-$RACINE/client}"
HOTE=127.0.0.1
PORT="${PORT:-7600}"
RAPIDE=0; SANS_VALGRIND=0; SEULEMENT=""
while [ $# -gt 0 ]; do
    case "$1" in
        --rapide) RAPIDE=1 ;;
        --sans-valgrind) SANS_VALGRIND=1 ;;
        --seulement) SEULEMENT="$2"; shift ;;
        *) echo "option inconnue : $1" >&2; exit 2 ;;
    esac
    shift
done

[ -x "$SERVEUR" ] || { echo "Serveur introuvable : $SERVEUR (lancer make)" >&2; exit 2; }
command -v nc >/dev/null || { echo "nc (netcat-openbsd) requis" >&2; exit 2; }
if nc -h 2>&1 | grep -q -- '-N'; then NC_FIN=(-N); else NC_FIN=(-q 1); fi
if env --default-signal=INT true 2>/dev/null; then NC_CTRLC=(env --default-signal=INT); SIG_CTRLC=INT
else NC_CTRLC=(); SIG_CTRLC=TERM; fi

# Protocole réel (Samy) ou stub : les tests métier en dépendent.
if [ -f "$RACINE/protocole.c" ]; then PROTO=reel; else PROTO=stub; fi
SANS_PROTO="protocole.c absent (stub ERR 501) : NON APPLICABLE a cette phase"

TRAVAIL="$(mktemp -d "${TMPDIR:-/tmp}/soc-collect-recette.XXXXXX")"
PIDS_A_TUER=()
nettoyer() {
    for p in "${PIDS_A_TUER[@]}"; do kill -9 "$p" 2>/dev/null; done
    rm -rf "$TRAVAIL"
}
trap nettoyer EXIT

# Sessions maintenues ouvertes : nc lit une FIFO jamais écrite.
FIFO="$TRAVAIL/fifo"; mkfifo "$FIFO"; exec 9<>"$FIFO"

NB_PASS=0; NB_FAIL=0; NB_SKIP=0
PREFIXE=()

# Format d'une ligne de journal (EX-15) :
#   2026-12-07T14:03:12 [WARN] s=12 127.0.0.1:51368 BUSY refuse
FORMAT_LIGNE='^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2} \[[!-~]+\] s=([0-9]+ [0-9.]+:[0-9]+|- serveur) [ -~]*$'

# ---------------------------------------------------------------- utilitaires
demarrer_serveur() {      # nom port [max_clients]
    local nom="$1"; shift
    local dir="$TRAVAIL/$nom"
    mkdir -p "$dir"
    ( cd "$dir" && exec "${PREFIXE[@]}" "$SERVEUR" "$@" ) \
        </dev/null >"$dir/stdout.log" 2>"$dir/stderr.log" 9>&- &
    local pid=$!
    printf -v "PID_$nom" '%s' "$pid"
    PIDS_A_TUER+=("$pid")
    for _ in $(seq 1 300); do            # prêt : START écrit dans le journal
        grep -q 'START' "$dir/stderr.log" 2>/dev/null && return 0
        kill -0 "$pid" 2>/dev/null || return 1
        sleep 0.1
    done
    return 1
}
soclog() { echo "$TRAVAIL/$1/soc.log"; }             # journal fichier
compter() { grep -c -- "$1" "$(soclog "$2")" 2>/dev/null || true; }
attendre_compte() {       # motif nom n : attend au moins n occurrences
    for _ in $(seq 1 100); do
        [ "$(compter "$1" "$2")" -ge "$3" ] && return 0
        sleep 0.1
    done
    return 1
}
nc_envoyer() {            # données port
    printf '%b' "$1" | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$2"
}
vivant() { kill -0 "$1" 2>/dev/null; }
nb_threads() { ps -o nlwp= -p "$1" | tr -d ' '; }
liste_fds() { ls "/proc/$1/fd" 2>/dev/null | awk '$1 > 2' | sort -n | tr '\n' ' '; }

lancer() {                # ID titre attendu fonction
    local id="$1" titre="$2" attendu="$3" fn="$4"
    [ -n "$SEULEMENT" ] && [ "$SEULEMENT" != "$id" ] && return
    echo "[$id] $titre"
    echo "  Attendu     : $attendu"
    OBTENU=""
    local t0=$EPOCHREALTIME rc
    "$fn"; rc=$?
    local duree; duree=$(awk -v a="$t0" -v b="$EPOCHREALTIME" 'BEGIN{printf "%.3f", b-a}')
    echo "  Obtenu      : $OBTENU"
    case $rc in
        0)  echo "  Resultat    : PASS   ($duree s)"; NB_PASS=$((NB_PASS + 1)) ;;
        77) echo "  Resultat    : SKIP"; NB_SKIP=$((NB_SKIP + 1)) ;;
        *)  echo "  Resultat    : FAIL   ($duree s)"; NB_FAIL=$((NB_FAIL + 1)) ;;
    esac
    echo
}

# Client C : les jobs TSan/ASan ne compilent que le serveur instrumenté ;
# on compile alors ./client (version normale) une fois, à la demande.
# client.c absent : tests du client NON APPLICABLES (SKIP), jamais PASS.
client_pret() {
    [ -x "$CLIENT" ] && return 0
    if [ ! -f "$RACINE/client.c" ]; then OBTENU="client.c absent : NON APPLICABLE"; return 77; fi
    if [ "$CLIENT" = "$RACINE/client" ] && make -C "$RACINE" -s client >/dev/null 2>&1 && [ -x "$CLIENT" ]; then
        return 0
    fi
    OBTENU="compilation du client impossible ($CLIENT)"
    return 1
}

# ------------------------------------------------------------------- serveur
P_MAIN=$PORT
demarrer_serveur main "$P_MAIN" 4 || { echo "Demarrage impossible :"; cat "$TRAVAIL/main/stderr.log"; exit 1; }
nc_envoyer "" "$P_MAIN" >/dev/null; sleep 0.5       # échauffement (TSan)
BASE_THREADS=$(nb_threads "$PID_main")

# --------------------------------------------------------- T1..T10 (sujet 2.4)
t1() {
    local l; l=$(nc_envoyer "" "$P_MAIN" | head -n 1)
    OBTENU="$l"
    [ "$l" = "HELLO SOC-Collect v1" ]
}
t2() {
    [ "$PROTO" = stub ] && { OBTENU="$SANS_PROTO"; return 77; }
    local out; out=$(nc_envoyer "ALERT WARN ids-01 scan de ports\nSTATS\n" "$P_MAIN" | tail -n +2)
    local l1 l2; l1=$(echo "$out" | sed -n 1p); l2=$(echo "$out" | sed -n 2p)
    OBTENU="\"$l1\" puis \"$l2\""
    [[ "$l1" =~ ^OK\ [0-9]+$ ]] && [[ "$l2" =~ ^STATS\ total=[0-9]+\ info=[0-9]+\ warn=[0-9]+\ crit=[0-9]+\ actifs=[0-9]+$ ]]
}
t3() {
    [ "$PROTO" = stub ] && { OBTENU="$SANS_PROTO"; return 77; }
    local out; out=$(nc_envoyer "FOO\nSTATS\n" "$P_MAIN" | tail -n +2)
    local l1 l2; l1=$(echo "$out" | sed -n 1p); l2=$(echo "$out" | sed -n 2p)
    OBTENU="\"$l1\" puis \"$l2\" (session maintenue)"
    [ "$l1" = "ERR 400 UNKNOWN_CMD" ] && [[ "$l2" =~ ^STATS\  ]]
}
t4() {
    [ "$PROTO" = stub ] && { OBTENU="$SANS_PROTO (decoupage TCP couvert par R04 du socle)"; return 77; }
    local f="$TRAVAIL/t4"
    { (printf 'STA'; sleep 1; printf 'TS\n'; sleep 0.5) | timeout 5 nc "${NC_FIN[@]}" "$HOTE" "$P_MAIN" >"$f"; } 2>/dev/null
    local n; n=$(tail -n +2 "$f" | grep -c '^STATS ')
    local tot; tot=$(tail -n +2 "$f" | wc -l)
    OBTENU="$n reponse(s) STATS, $tot ligne(s) au total"
    [ "$n" -eq 1 ] && [ "$tot" -eq 1 ]
}
t5() {
    local long; long=$(head -c 1000 /dev/zero | tr '\0' 'A')
    local suivante="STATS"
    local out; out=$(nc_envoyer "$long\n$suivante\n" "$P_MAIN" | tail -n +2)
    local l1 l2 n; l1=$(echo "$out" | sed -n 1p); l2=$(echo "$out" | sed -n 2p); n=$(echo "$out" | wc -l)
    OBTENU="\"$l1\" puis \"$l2\""
    [ "$l1" = "ERR 413 LINE_TOO_LONG" ] && [ "$n" -eq 2 ] || return 1
    if [ "$PROTO" = reel ]; then [[ "$l2" =~ ^STATS\  ]]
    else OBTENU="$OBTENU (commande suivante traitee par le stub)"; [ -n "$l2" ]; fi
}
t6() {
    demarrer_serveur sat "$((PORT + 1))" 4 || { OBTENU="demarrage impossible"; return 1; }
    local p=$((PORT + 1)) i pids=() busy=0
    for i in 1 2 3 4 5 6; do               # max_clients + 2, en arrière-plan
        nc "$HOTE" "$p" <"$FIFO" >"$TRAVAIL/sat/c$i" 2>/dev/null & pids+=($!)
    done
    attendre_compte 'BUSY refuse' sat 2
    attendre_compte ' CONNECT$' sat 4
    sleep 0.3
    local threads; threads=$(nb_threads "$PID_sat")
    for i in 1 2 3 4 5 6; do grep -q '^BUSY' "$TRAVAIL/sat/c$i" && busy=$((busy + 1)); done
    kill "${pids[@]}" 2>/dev/null; wait "${pids[@]}" 2>/dev/null
    attendre_compte 'DISCONNECT' sat 4
    sleep 0.3
    # Compteur revenu à 0 : 4 nouvelles sessions simultanées sont acceptées.
    pids=()
    for i in 1 2 3 4; do nc "$HOTE" "$p" <"$FIFO" >"$TRAVAIL/sat/d$i" 2>/dev/null & pids+=($!); done
    attendre_compte ' CONNECT$' sat 8
    sleep 0.3
    local hello=0
    for i in 1 2 3 4; do grep -q '^HELLO' "$TRAVAIL/sat/d$i" && hello=$((hello + 1)); done
    local actifs=""
    if [ "$PROTO" = reel ]; then
        kill "${pids[@]}" 2>/dev/null; wait "${pids[@]}" 2>/dev/null; pids=()
        attendre_compte 'DISCONNECT' sat 8; sleep 0.3
        actifs=$(nc_envoyer "STATS\n" "$p" | sed -n 2p | grep -oE 'actifs=[0-9]+')
    fi
    # pids peut être vide ici (branche protocole réel) : « wait » sans
    # argument attendrait TOUS les processus, serveurs de test compris.
    if [ "${#pids[@]}" -gt 0 ]; then kill "${pids[@]}" 2>/dev/null; wait "${pids[@]}" 2>/dev/null; fi
    OBTENU="BUSY recus : $busy/2 ; threads pendant la saturation : $threads (repos $BASE_THREADS + 4) ; apres fermeture, 4 nouvelles sessions acceptees : $hello/4 ${actifs:+; STATS $actifs}"
    [ "$busy" -eq 2 ] && [ "$threads" -le $((BASE_THREADS + 4)) ] && [ "$hello" -eq 4 ] \
        && { [ "$PROTO" = stub ] || [ "$actifs" = "actifs=1" ]; }
}
t7() {
    [ "$PROTO" = stub ] && { OBTENU="$SANS_PROTO"; return 77; }
    # 4 sondes envoient chacune 25 alertes au même instant (barrière : FIFO).
    local go="$TRAVAIL/t7go" i pids=()
    for i in 1 2 3 4; do
        ( while [ ! -e "$go" ]; do sleep 0.01; done      # barrière de départ
          for j in $(seq 1 25); do printf 'ALERT CRIT sonde-%s concurrence %s\n' "$i" "$j"; done \
              | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$P_MAIN" >"$TRAVAIL/t7_$i" ) & pids+=($!)
    done
    sleep 0.3
    : >"$go"
    wait "${pids[@]}"
    local ids; ids=$(cat "$TRAVAIL"/t7_* | grep -oE '^OK [0-9]+' | awk '{print $2}')
    local n; n=$(echo "$ids" | grep -c .)
    local u; u=$(echo "$ids" | sort -u | grep -c .)
    OBTENU="$n reponses OK, $u identifiants distincts (100 attendus)"
    [ "$n" -eq 100 ] && [ "$u" -eq 100 ]
}
t8() {
    [ "$RAPIDE" -eq 1 ] && { OBTENU="non execute (--rapide)"; return 77; }
    local avant; avant=$(compter 'cause=timeout' main)
    local t0=$EPOCHREALTIME out
    out=$(timeout 75 nc "$HOTE" "$P_MAIN" </dev/null 2>/dev/null | tail -n +2 | head -n 1)
    local d; d=$(awk -v a="$t0" -v b="$EPOCHREALTIME" 'BEGIN{printf "%.1f", b-a}')
    attendre_compte 'cause=timeout' main $((avant + 1))
    OBTENU="\"$out\" apres $d s ; DISCONNECT cause=timeout journalise : +$(( $(compter 'cause=timeout' main) - avant ))"
    [ "$out" = "ERR 408 TIMEOUT" ] && awk -v d="$d" 'BEGIN{exit !(d >= 59 && d <= 70)}' \
        && [ "$(compter 'cause=timeout' main)" -gt "$avant" ]
}
t9() {
    local avant; avant=$(compter 'DISCONNECT' main)
    "${NC_CTRLC[@]}" nc "$HOTE" "$P_MAIN" <"$FIFO" >/dev/null 2>&1 &
    local p=$!
    sleep 0.5
    kill -"$SIG_CTRLC" "$p" 2>/dev/null
    wait "$p" 2>/dev/null
    attendre_compte 'DISCONNECT' main $((avant + 1))
    local apres; apres=$(compter 'DISCONNECT' main)
    local l; l=$(nc_envoyer "" "$P_MAIN" | head -n 1)
    OBTENU="nc interrompu par SIG$SIG_CTRLC ; DISCONNECT +$((apres - avant)) dans soc.log ; serveur $(vivant "$PID_main" && echo vivant || echo MORT) ; nouvelle connexion : \"$l\""
    vivant "$PID_main" && [ "$apres" -gt "$avant" ] && [ "$l" = "HELLO SOC-Collect v1" ]
}
t10() {
    [ "$SANS_VALGRIND" -eq 1 ] && { OBTENU="non execute (--sans-valgrind)"; return 77; }
    command -v valgrind >/dev/null || { OBTENU="valgrind absent"; return 77; }
    PREFIXE=(valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes)
    demarrer_serveur vg "$((PORT + 4))" 4 || { PREFIXE=(); OBTENU="demarrage impossible"; return 1; }
    PREFIXE=()
    local p=$((PORT + 4)) i pids=()
    # 20 connexions : 8 normales, 4 maintenues + 2 refus BUSY, 2 avec lignes
    # trop longues (fermeture), 1 octet nul, 1 silencieuse, 2 Ctrl+C.
    for i in 1 2 3 4 5 6 7 8; do nc_envoyer "PING\nSTATS\nQUIT\n" "$p" >/dev/null; done
    for i in 1 2 3 4; do nc "$HOTE" "$p" <"$FIFO" >/dev/null 2>&1 & pids+=($!); done
    attendre_compte ' CONNECT$' vg 12
    for i in 1 2; do nc_envoyer "" "$p" >/dev/null; done
    kill "${pids[@]}" 2>/dev/null; wait "${pids[@]}" 2>/dev/null
    attendre_compte 'DISCONNECT' vg 12
    local long; long=$(head -c 400 /dev/zero | tr '\0' 'D')
    for i in 1 2; do nc_envoyer "$long\n$long\n$long\n" "$p" >/dev/null; done
    nc_envoyer "AB\x00CD\n" "$p" >/dev/null
    nc_envoyer "" "$p" >/dev/null
    for i in 1 2; do
        "${NC_CTRLC[@]}" nc "$HOTE" "$p" <"$FIFO" >/dev/null 2>&1 & local q=$!
        sleep 0.5; kill -"$SIG_CTRLC" "$q" 2>/dev/null; wait "$q" 2>/dev/null
    done
    attendre_compte 'DISCONNECT' vg 18
    sleep 1
    local nconn; nconn=$(compter ' CONNECT$' vg)
    local nbusy; nbusy=$(compter 'BUSY refuse' vg)
    kill -INT "$PID_vg"; wait "$PID_vg"; local rc=$?
    local log="$TRAVAIL/vg/valgrind.log"
    grep -E '^==[0-9]+==' "$TRAVAIL/vg/stderr.log" >"$log"
    {
        echo "# Sortie Valgrind du test T10 (tests/scenario.sh)"
        echo "# Date : $(date '+%Y-%m-%dT%H:%M:%S') ; $(uname -srm) ; $(valgrind --version)"
        echo "# Commande : valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes $SERVEUR $p 4"
        echo "# Connexions : $nconn sessions + $nbusy refus BUSY = $((nconn + nbusy))"
        cat "$log"
    } >"$RACINE/tests/valgrind.txt"
    local tot std her
    tot=$(sed -nE 's/.*FILE DESCRIPTORS: ([0-9]+) open.*/\1/p' "$log")
    std=$(sed -nE 's/.*FILE DESCRIPTORS: [0-9]+ open \(([0-9]+) std\).*/\1/p' "$log")
    her=$(awk '/Open file descriptor [0-9]+:/ { match($0, /descriptor [0-9]+/); n = substr($0, RSTART + 11, RLENGTH - 11) + 0 }
               /<inherited from parent>/ && n > 2 { c++ } END { print c + 0 }' "$log")
    local srv=$(( ${tot:-999} - ${std:-0} - her ))
    local heap; heap=$(grep -oE 'All heap blocks were freed|definitely lost: [0-9,]+ bytes' "$log" | head -n 1)
    local err; err=$(grep -oE 'ERROR SUMMARY: [0-9]+ errors' "$log")
    OBTENU="$((nconn + nbusy)) connexions ($nbusy BUSY) ; $heap ; $srv descripteur(s) client ouvert(s) ; $err ; code $rc (tests/valgrind.txt)"
    [ "$((nconn + nbusy))" -eq 20 ] && grep -q 'All heap blocks were freed' "$log" \
        && grep -q 'ERROR SUMMARY: 0 errors' "$log" && [ "$srv" -eq 0 ] && [ "$rc" -eq 0 ]
}

# ------------------------------------------------------- journal (EX-15)
s1() {
    local f; f=$(soclog main)
    [ -f "$f" ] || { OBTENU="soc.log absent"; return 1; }
    local mode; mode=$(stat -c '%a' "$f")
    local n; n=$(wc -l <"$f")
    local mauvais; mauvais=$(grep -cvE "$FORMAT_LIGNE" "$f" || true)
    local evts="" e
    for e in START CONNECT DISCONNECT LINE_TOO_LONG; do grep -q "$e" "$f" && evts="$evts $e"; done
    local busy; busy=$(compter 'BUSY refuse' sat)
    # Même contenu sur stderr que dans le fichier (EX-15 : fichier ET stderr).
    local err_ok; err_ok=$(grep -E "$FORMAT_LIGNE" "$TRAVAIL/main/stderr.log" | cmp -s - "$f" && echo oui || echo non)
    OBTENU="permissions $mode ; $n lignes, $mauvais non conforme(s) ; evenements :$evts ; BUSY (serveur sat) : $busy ; stderr identique au fichier : $err_ok"
    [ "$mode" = 600 ] && [ "$n" -gt 0 ] && [ "$mauvais" -eq 0 ] && [ "$evts" = " START CONNECT DISCONNECT LINE_TOO_LONG" ] \
        && [ "$busy" -ge 1 ] && [ "$err_ok" = oui ]
}
s2() {
    # Tentative de falsification : \r, ESC, DEL, octets non ASCII et une
    # fausse ligne de journal dans les données du client.
    local f; f=$(soclog main)
    local avant; avant=$(wc -l <"$f")
    nc_envoyer "ALERT INFO ids-01 x\r2026-01-01T00:00:00 [CRIT] s=- serveur FAUX\x1b[2J\x7f\xc3\xa9\n" "$P_MAIN" >/dev/null
    nc_envoyer "QUIT\r\n" "$P_MAIN" >/dev/null
    sleep 0.3
    local faux; faux=$(grep -cE '^2026-01-01T00:00:00' "$f" || true)
    local mauvais; mauvais=$(grep -cvE "$FORMAT_LIGNE" "$f" || true)
    local neutre; neutre=$(grep -c 'FAUX\\x1b\[2J\\x7f\\xc3\\xa9' "$f" || true)
    OBTENU="$(( $(wc -l <"$f") - avant )) ligne(s) ajoutee(s) ; fausses lignes : $faux ; lignes non conformes : $mauvais"
    [ "$faux" -eq 0 ] && [ "$mauvais" -eq 0 ] || return 1
    if [ "$PROTO" = reel ]; then
        # Selon protocole.c, l'alerte est journalisée (neutralisée) ou refusée.
        OBTENU="$OBTENU ; occurrences neutralisees (\\xNN) : $neutre"
    else
        OBTENU="$OBTENU (stub : contenu client non journalise ; neutralisation prouvee par make test-journal J04)"
    fi
}
s3() {
    # Octet nul : refus explicite, session maintenue, rien d'anormal au journal.
    local out; out=$(nc_envoyer "AB\x00CD\nPING\n" "$P_MAIN" | tail -n +2)
    local l1 n; l1=$(echo "$out" | sed -n 1p); n=$(echo "$out" | wc -l)
    OBTENU="\"$l1\" puis $((n - 1)) reponse"
    [ "$l1" = "ERR 400 BAD_CHAR" ] && [ "$n" -eq 2 ]
}
m1() {
    [ "$PROTO" = stub ] && { OBTENU="$SANS_PROTO"; return 77; }
    # 6 cas de la grille 3.1 : manquant, en trop, hors bornes, non conforme.
    local cas=("ALERT" "ALERT INFO" "ALERT INFO ids-01" "ALERT FOO ids-01 msg"
               "ALERT INFO source!invalide msg" "STATS en_trop")
    local c ok=0 detail=""
    for c in "${cas[@]}"; do
        local r; r=$(nc_envoyer "$c\n" "$P_MAIN" | sed -n 2p)
        [[ "$r" =~ ^ERR\ 400\  ]] && ok=$((ok + 1))
        detail="$detail [$c -> $r]"
    done
    OBTENU="$ok/${#cas[@]} erreurs explicites :$detail"
    [ "$ok" -eq "${#cas[@]}" ] && vivant "$PID_main"
}
s4() {
    # Aucun rapport ThreadSanitizer / AddressSanitizer / UBSan dans les
    # sorties des serveurs lancés (utile avec SERVEUR=serveur_tsan|asan).
    local n; n=$(cat "$TRAVAIL"/*/stderr.log 2>/dev/null \
        | grep -cE 'WARNING: ThreadSanitizer|ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:' || true)
    OBTENU="$n rapport(s) de sanitizer ($(basename "$SERVEUR"))"
    [ "$n" -eq 0 ]
}

# ------------------------------------------------------- client (EX-16, 17)
c1() {
    client_pret || return $?
    local out; out=$(printf 'PING\nSTATS\n' | timeout 10 "$CLIENT" "$HOTE" "$P_MAIN"); local rc=$?
    local l1 n; l1=$(echo "$out" | head -n 1); n=$(echo "$out" | tail -n +2 | wc -l)
    OBTENU="banniere \"$l1\", $n reponse(s) pour 2 lignes, code $rc"
    [ "$l1" = "HELLO SOC-Collect v1" ] && [ "$n" -eq 2 ] && [ "$rc" -eq 0 ]
}
c2() {
    client_pret || return $?
    local t0=$EPOCHREALTIME
    local out; out=$(printf 'PING-FRAGMENTE\n' | timeout 20 "$CLIENT" "$HOTE" "$P_MAIN" -frag 3); local rc=$?
    local d; d=$(awk -v a="$t0" -v b="$EPOCHREALTIME" 'BEGIN{printf "%.2f", b-a}')
    local n; n=$(echo "$out" | tail -n +2 | wc -l)
    # 15 octets en morceaux de 3 : 5 morceaux, donc au moins 4 pauses de 100 ms.
    OBTENU="15 octets en 5 morceaux : $n reponse, duree $d s, code $rc"
    [ "$n" -eq 1 ] && [ "$rc" -eq 0 ] && awk -v d="$d" 'BEGIN{exit !(d >= 0.4)}'
}
c3() {
    client_pret || return $?
    demarrer_serveur plein "$((PORT + 5))" 1 || { OBTENU="demarrage impossible"; return 1; }
    nc "$HOTE" "$((PORT + 5))" <"$FIFO" >/dev/null 2>&1 & local q=$!
    attendre_compte ' CONNECT$' plein 1
    local out; out=$(timeout 10 "$CLIENT" "$HOTE" "$((PORT + 5))" </dev/null 2>/dev/null); local rc=$?
    kill "$q" 2>/dev/null; wait "$q" 2>/dev/null
    OBTENU="affiche \"$out\", code $rc"
    [ "$out" = "BUSY" ] && [ "$rc" -eq 3 ]
}
c4() {
    client_pret || return $?
    # Le serveur ferme (3 lignes trop longues) alors que stdin reste ouvert :
    # le client doit le détecter et s'arrêter seul.
    local long; long=$(head -c 400 /dev/zero | tr '\0' 'E')
    local out
    out=$(timeout 6 "$CLIENT" "$HOTE" "$P_MAIN" < <(printf '%s\n%s\n%s\n' "$long" "$long" "$long"; sleep 8)); local rc=$?
    local n; n=$(echo "$out" | grep -c '^ERR 413')
    OBTENU="$n x ERR 413 affiches, code $rc (124 = bloque)"
    [ "$n" -eq 3 ] && [ "$rc" -eq 0 ]
}

echo "Recette SOC-Collect (tests/scenario.sh)"
echo "Date        : $(date '+%Y-%m-%dT%H:%M:%S')"
echo "Systeme     : $(uname -srm)"
echo "Compilateur : $(gcc --version 2>/dev/null | head -n 1)"
echo "Serveur     : $SERVEUR"
echo "Modules     : protocole=$PROTO journal=$( [ -f "$RACINE/journal.c" ] && echo reel || echo stub ) client=$( [ -x "$CLIENT" ] && echo reel || echo absent )"
echo "------------------------------------------------------------------------"
lancer T1  "Banniere" "HELLO SOC-Collect v1" t1
lancer T2  "Commande nominale" "OK <id> puis STATS conforme" t2
lancer T3  "Commande inconnue" "ERR 400 UNKNOWN_CMD, session maintenue" t3
lancer T4  "Fragmentation" "une seule reponse STATS" t4
lancer T5  "Ligne trop longue (1 000 caracteres)" "ERR 413 LINE_TOO_LONG puis la commande suivante fonctionne" t5
lancer T6  "Saturation (max_clients + 2)" "exactement 2 BUSY, compteur revenu a 0" t6
lancer T7  "Concurrence metier" "identifiants tous distincts" t7
lancer T8  "Inactivite" "ERR 408 TIMEOUT apres 60 s, DISCONNECT journalise" t8
lancer T9  "Deconnexion brutale (Ctrl+C)" "pas de plantage, DISCONNECT journalise" t9
lancer T10 "Fuites : 20 connexions sous Valgrind" "0 octet perdu, aucun descripteur client ouvert" t10
lancer S1  "Journal : format, permissions, fichier + stderr (EX-15)" "600, lignes conformes, evenements reseau presents" s1
lancer S2  "Falsification du journal (EX-15)" "aucune fausse ligne, contenu neutralise" s2
lancer S3  "Octet nul dans une ligne" "ERR 400 BAD_CHAR, session maintenue" s3
lancer M1  "Entrees malformees (grille 3.1)" "ERR 400 explicite pour chaque cas" m1
lancer C1  "Client interactif (EX-16)" "banniere puis une reponse par ligne" c1
lancer C2  "Client -frag 3 (EX-17)" "une reponse, pauses de 100 ms" c2
lancer C3  "Client face a BUSY (EX-16)" "BUSY affiche, code 3" c3
lancer C4  "Client : fermeture par le serveur (EX-16)" "arret propre sans attendre stdin" c4

# Arrêt du serveur principal, puis extrait du journal (preuve, >= 30 lignes)
# et vérification finale des sanitizers (S4) une fois les serveurs arrêtés.
kill -INT "$PID_main" 2>/dev/null; wait "$PID_main" 2>/dev/null
for nom in sat plein; do v="PID_$nom"; [ -n "${!v:-}" ] && { kill -INT "${!v}" 2>/dev/null; wait "${!v}" 2>/dev/null; }; done
if [ -z "$SEULEMENT" ] && [ "$RAPIDE" -eq 0 ]; then    # recette complète seulement
    {
        cat "$(soclog main)"
        [ -f "$(soclog sat)" ] && cat "$(soclog sat)"
    } >"$RACINE/tests/extrait_soc.log"
fi
lancer S4  "Sanitizers : aucun rapport dans les sorties serveur" "0 rapport" s4
echo "------------------------------------------------------------------------"
echo "Bilan : $((NB_PASS + NB_FAIL + NB_SKIP)) tests  |  PASS $NB_PASS  |  FAIL $NB_FAIL  |  SKIP $NB_SKIP"
[ "$NB_FAIL" -eq 0 ]
