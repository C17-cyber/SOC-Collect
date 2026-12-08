#!/usr/bin/env bash
# =============================================================================
#  tests/scenario.sh — Recette automatisée de SOC-Collect
#  Responsable : Joseph (QA)
#
#  Tests officiels T1..T10 du sujet + tests complémentaires (C..) + bonus (B..).
#  Chaque test vérifie la VRAIE réponse du serveur ; aucun test n'est déclaré
#  réussi sans assertion. Tout tourne sur 127.0.0.1, sur des serveurs lancés
#  par ce script dans un dossier temporaire, et arrêtés à la fin.
#
#  Usage : bash tests/scenario.sh [--rapide] [--sans-valgrind] [--seulement ID]
#    --rapide         saute T8 (attente de 60 s) : résultat SKIP
#    --sans-valgrind  saute T10 (Valgrind)        : résultat SKIP
#    --seulement ID   n'exécute que le test ID (ex. T10)
#  Variables : SERVEUR, CLIENT (binaires), PORT (défaut 7100 ; utilise
#              PORT..PORT+3).
#  Code de sortie : 0 si aucun FAIL, 1 sinon, 2 si l'environnement manque.
# =============================================================================
set -u

RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SERVEUR="${SERVEUR:-$RACINE/serveur}"
CLIENT="${CLIENT:-$RACINE/client}"
PORT="${PORT:-7100}"
PORT_T8=$((PORT + 1))
PORT_T10=$((PORT + 2))
PORT_IP=$((PORT + 3))
HOTE=127.0.0.1

RAPIDE=0
SANS_VALGRIND=0
SEULEMENT=""
while [ $# -gt 0 ]; do
    case "$1" in
        --rapide)        RAPIDE=1 ;;
        --sans-valgrind) SANS_VALGRIND=1 ;;
        --seulement)     shift; SEULEMENT="${1:-}" ;;
        *) echo "Option inconnue : $1" >&2; exit 2 ;;
    esac
    shift
done

# ---- Affichage --------------------------------------------------------------
if [ -t 1 ]; then
    R=$'\e[31m'; V=$'\e[32m'; J=$'\e[33m'; G=$'\e[1m'; F=$'\e[2m'; N=$'\e[0m'
else
    R=""; V=""; J=""; G=""; F=""; N=""
fi
LIGNE="------------------------------------------------------------------------"

# ---- Pré-requis -------------------------------------------------------------
for outil in nc timeout ps; do
    command -v "$outil" >/dev/null 2>&1 || {
        echo "Outil manquant : $outil" >&2; exit 2; }
done
for bin in "$SERVEUR" "$CLIENT"; do
    [ -x "$bin" ] || { echo "Binaire absent : $bin (lancer make)" >&2; exit 2; }
done

# Option de netcat pour fermer après l'envoi : -N (OpenBSD) ou -q 1 (Debian).
if nc -h 2>&1 | grep -q -- '-N'; then NC_FIN=(-N); else NC_FIN=(-q 1); fi

# Un shell non interactif lance les commandes en arrière-plan avec SIGINT
# IGNORÉ : "kill -INT" n'aurait aucun effet sur nc. env --default-signal
# (coreutils >= 8.31) rétablit le comportement de Ctrl+C ; à défaut, SIGTERM.
if env --default-signal=INT true 2>/dev/null; then
    NC_CTRLC=(env --default-signal=INT); SIG_CTRLC=INT
else
    NC_CTRLC=(); SIG_CTRLC=TERM
fi

TRAVAIL="$(mktemp -d "${TMPDIR:-/tmp}/soc-collect-recette.XXXXXX")"
PIDS_A_TUER=()

nettoyer() {
    for p in "${PIDS_A_TUER[@]}"; do
        kill "$p" 2>/dev/null
    done
    wait 2>/dev/null
    [ "${GARDER:-0}" = 1 ] || rm -rf "$TRAVAIL"
}
trap nettoyer EXIT

# ---- Utilitaires ------------------------------------------------------------

# Envoie des octets (séquences \n, \r, \0 interprétées) et affiche la réponse.
# $1 = données, $2 = port (optionnel)
nc_envoyer() {
    printf '%b' "$1" | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "${2:-$PORT}"
}

# Démarre un serveur dans $TRAVAIL/<nom> ; positionne PID_<nom>.
# $1 = nom, $2.. = arguments du serveur. PREFIXE (tableau) : lanceur éventuel.
demarrer_serveur() {
    local nom="$1"; shift
    local dir="$TRAVAIL/$nom"
    mkdir -p "$dir"
    ( cd "$dir" && exec "${PREFIXE[@]}" "$SERVEUR" "$@" ) \
        </dev/null >"$dir/stdout.log" 2>"$dir/stderr.log" &
    local pid=$!
    printf -v "PID_$nom" '%s' "$pid"
    PIDS_A_TUER+=("$pid")
    # Prêt quand la ligne START est dans le journal (pas de connexion parasite).
    for _ in $(seq 1 300); do
        grep -q ' START ' "$dir/soc.log" 2>/dev/null && return 0
        kill -0 "$pid" 2>/dev/null || return 1
        sleep 0.1
    done
    return 1
}
PREFIXE=()

journal() { cat "$TRAVAIL/$1/soc.log"; }
compter() { grep -c -- "$1" "$TRAVAIL/$2/soc.log"; }   # motif, nom serveur

stats_champ() {   # $1 = champ (total, actifs...), $2 = port
    nc_envoyer 'STATS\n' "${2:-$PORT}" | grep '^STATS' \
        | sed -n "s/.*[ ]$1=\([0-9]*\).*/\1/p"
}

# ---- Moteur de tests --------------------------------------------------------
NB_PASS=0; NB_FAIL=0; NB_SKIP=0
OBTENU=""

# lancer ID "Titre" "Description" "Attendu" fonction
lancer() {
    local id="$1" titre="$2" desc="$3" attendu="$4" fonction="$5"
    if [ -n "$SEULEMENT" ] && [ "$SEULEMENT" != "$id" ]; then return; fi

    OBTENU=""
    local t0 t1 ms rc etat
    t0=$(date +%s%N)
    "$fonction"
    rc=$?
    t1=$(date +%s%N)
    ms=$(( (t1 - t0) / 1000000 ))

    case $rc in
        0)  etat="${V}PASS${N}"; NB_PASS=$((NB_PASS + 1)) ;;
        77) etat="${J}SKIP${N}"; NB_SKIP=$((NB_SKIP + 1)) ;;
        *)  etat="${R}FAIL${N}"; NB_FAIL=$((NB_FAIL + 1)) ;;
    esac
    printf '%s\n' "${F}${LIGNE}${N}"
    printf '%s[%s]%s %s\n' "$G" "$id" "$N" "$titre"
    printf '  Description : %s\n' "$desc"
    printf '  Attendu     : %s\n' "$attendu"
    printf '  Obtenu      : %s\n' "$(printf '%s' "$OBTENU" | sed '2,$s/^/                /')"
    printf '  Resultat    : %s   (%d.%03d s)\n' "$etat" $((ms / 1000)) $((ms % 1000))
}

# =============================================================================
#  Tests officiels T1..T10
# =============================================================================

t1() {
    local r; r=$(nc_envoyer '' | head -n 1)
    OBTENU="$r"
    [ "$r" = "HELLO SOC-Collect v1" ]
}

t2() {
    local r; r=$(nc_envoyer 'ALERT WARN ids-01 Scan de ports sur 10.0.0.5\n')
    OBTENU="$(printf '%s' "$r" | sed -n 2p)"
    printf '%s\n' "$r" | sed -n 2p | grep -Eq '^OK [0-9]+$' \
        && compter 'ALERT id=.* source=ids-01 msg=Scan de ports sur 10.0.0.5' principal >/dev/null
}

t3() {
    local r; r=$(nc_envoyer 'FOO\nSTATS\n')
    OBTENU="$(printf '%s' "$r" | sed -n '2,3p')"
    [ "$(printf '%s\n' "$r" | sed -n 2p)" = "ERR 400 UNKNOWN_CMD" ] \
        && printf '%s\n' "$r" | sed -n 3p | grep -q '^STATS total='
}

t4() {
    local r
    r=$( (printf 'STA'; sleep 1; printf 'TS\n') \
         | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$PORT")
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    [ "$(printf '%s\n' "$r" | grep -c '^STATS ')" -eq 1 ] \
        && ! printf '%s\n' "$r" | grep -q '^ERR'
}

t5() {
    local longue; longue=$(head -c 1000 /dev/zero | tr '\0' 'A')
    local r; r=$(nc_envoyer "${longue}\nSTATS\n")
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    [ "$(printf '%s\n' "$r" | sed -n 2p)" = "ERR 413 LINE_TOO_LONG" ] \
        && printf '%s\n' "$r" | sed -n 3p | grep -q '^STATS total='
}

t6() {
    local d="$TRAVAIL/t6"; mkdir -p "$d"
    local pids=() i
    # 4 clients occupent les places (6 s), puis 2 de plus : max_clients + 2.
    for i in 1 2 3 4 5 6; do
        sleep 6 | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$PORT" >"$d/nc$i.out" &
        pids+=($!)
        sleep 0.3
    done
    sleep 0.5
    local threads; threads=$(ps -o nlwp= -p "$PID_principal" | tr -d ' ')
    # Le client C doit lui aussi recevoir BUSY et sortir avec le code 2.
    "$CLIENT" "$HOTE" "$PORT" </dev/null >"$d/client.out" 2>&1
    local rc_client=$?
    wait "${pids[@]}"
    sleep 0.3
    local busy; busy=$(cat "$d"/nc*.out | grep -c '^BUSY$')
    local actifs; actifs=$(stats_champ actifs)
    OBTENU="BUSY recus par les 6 nc : $busy ; threads pendant saturation : $threads (1 principal + 4 sessions$([ "${THREADS_EXTRA:-0}" -gt 0 ] && echo " + ${THREADS_EXTRA} runtime TSan")) ; client C : code $rc_client ($(head -n1 "$d/client.out")) ; actifs apres fermeture : $actifs (= la connexion STATS elle-meme)"
    [ "$busy" -eq 2 ] && [ "$threads" -eq $((5 + ${THREADS_EXTRA:-0})) ] && [ "$rc_client" -eq 2 ] \
        && [ "$actifs" -eq 1 ] && [ "$(compter 'BUSY refuse' principal)" -ge 3 ]
}

t7() {
    local d="$TRAVAIL/t7"; mkdir -p "$d"
    local avant; avant=$(stats_champ total)
    local c i pids=()
    for c in 1 2 3 4; do
        for i in $(seq 1 100); do
            printf 'ALERT CRIT t7-sonde%d alerte simultanee %d\n' "$c" "$i"
        done >"$d/req$c"
    done
    # Les 4 sondes se connectent, puis envoient toutes au même instant.
    for c in 1 2 3 4; do
        (sleep 0.5; cat "$d/req$c") \
            | timeout 30 nc "${NC_FIN[@]}" "$HOTE" "$PORT" >"$d/rep$c" &
        pids+=($!)
    done
    wait "${pids[@]}"
    local nb_ok uniques apres
    nb_ok=$(cat "$d"/rep* | grep -c '^OK [0-9]*$')
    uniques=$(cat "$d"/rep* | grep '^OK [0-9]*$' | sort -u | wc -l)
    apres=$(stats_champ total)
    OBTENU="4 sondes x 100 ALERT : $nb_ok OK, $uniques id distincts ; STATS total $avant -> $apres (+$((apres - avant)))"
    [ "$nb_ok" -eq 400 ] && [ "$uniques" -eq 400 ] && [ $((apres - avant)) -eq 400 ]
}

# T8 est lancé en arrière-plan dès le début (serveur dédié) pour ne pas
# allonger la recette de 60 s ; le résultat est relevé à la fin.
t8_demarrer() {
    demarrer_serveur inactivite "$PORT_T8" 2 || return 1
    (
        t0=$(date +%s%N)
        # nc sans -N et stdin vide : rien n'est envoyé, nc attend la fermeture.
        timeout 90 nc "$HOTE" "$PORT_T8" </dev/null >"$TRAVAIL/inactivite/t8.out"
        t1=$(date +%s%N)
        echo $(( (t1 - t0) / 1000000 )) >"$TRAVAIL/inactivite/t8.ms"
    ) &
    PID_T8=$!
}

t8() {
    if [ "$RAPIDE" = 1 ]; then
        OBTENU="non execute (--rapide)"; return 77
    fi
    wait "$PID_T8"
    local ms; ms=$(cat "$TRAVAIL/inactivite/t8.ms" 2>/dev/null || echo 0)
    local rep; rep=$(sed -n 2p "$TRAVAIL/inactivite/t8.out")
    OBTENU="$rep apres $((ms / 1000)).$(printf '%03d' $((ms % 1000))) s ; journal : $(grep -c 'TIMEOUT' "$TRAVAIL/inactivite/soc.log") ligne(s) TIMEOUT"
    [ "$rep" = "ERR 408 TIMEOUT" ] && [ "$ms" -ge 59000 ] && [ "$ms" -le 66000 ] \
        && grep -q 'DISCONNECT cause=timeout' "$TRAVAIL/inactivite/soc.log"
}

t9() {
    local avant; avant=$(compter 'DISCONNECT cause=fermeture par le client' principal)
    sleep 30 | "${NC_CTRLC[@]}" nc "$HOTE" "$PORT" >/dev/null &
    local pid_nc=$!                         # $! = dernier processus du tube : nc
    sleep 0.5
    kill -"$SIG_CTRLC" "$pid_nc"            # équivalent de Ctrl+C sur nc
    sleep 0.5
    local nc_mort=oui; kill -0 "$pid_nc" 2>/dev/null && nc_mort=non
    local apres; apres=$(compter 'DISCONNECT cause=fermeture par le client' principal)
    local vivant=non
    kill -0 "$PID_principal" 2>/dev/null && vivant=oui
    pkill -P $$ -x sleep 2>/dev/null
    OBTENU="nc tue par SIG$SIG_CTRLC : $nc_mort ; serveur vivant : $vivant ; DISCONNECT journalises : $avant -> $apres"
    [ "$nc_mort" = oui ] && [ "$vivant" = oui ] && [ "$apres" -gt "$avant" ]
}

# T10 : 20 connexions (nominales, BUSY, erreurs, coupures) sous Valgrind,
# puis arrêt propre (SIGINT) pour obtenir le rapport complet.
t10() {
    if [ "$SANS_VALGRIND" = 1 ]; then
        OBTENU="non execute (--sans-valgrind)"; return 77
    fi
    if ! command -v valgrind >/dev/null 2>&1; then
        OBTENU="valgrind absent de l'environnement"; return 77
    fi
    # Rapport Valgrind sur stderr (et non --log-file, que --track-fds
    # compterait lui-même comme un descripteur ouvert hérité).
    PREFIXE=(valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes
             --error-exitcode=99)
    demarrer_serveur valgrind "$PORT_T10" 4 || { PREFIXE=(); OBTENU="demarrage impossible"; return 1; }
    PREFIXE=()
    local d="$TRAVAIL/valgrind" i pids=()

    # 8 sessions nominales
    for i in $(seq 1 8); do
        nc_envoyer "ALERT INFO vg-$i test valgrind $i\nSTATS\nLAST 3\nQUIT\n" "$PORT_T10" >/dev/null
    done
    # 6 sessions simultanées : 4 acceptées + 2 BUSY
    for i in 1 2 3 4 5 6; do
        sleep 3 | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$PORT_T10" >"$d/busy$i.out" &
        pids+=($!)
        sleep 0.3
    done
    wait "${pids[@]}"
    # 3 sessions en erreur : commande inconnue, 3 lignes trop longues, octet nul
    local longue; longue=$(head -c 2000 /dev/zero | tr '\0' 'B')
    nc_envoyer 'FOO\nALERT DEBUG x y\n' "$PORT_T10" >/dev/null
    nc_envoyer "${longue}\n${longue}\n${longue}\nSTATS\n" "$PORT_T10" >/dev/null
    nc_envoyer 'STA\0TS\n' "$PORT_T10" >/dev/null
    # 3 coupures brutales
    for i in 1 2 3; do
        sleep 10 | "${NC_CTRLC[@]}" nc "$HOTE" "$PORT_T10" >/dev/null &
        local pid_nc=$!
        sleep 0.3
        kill -"$SIG_CTRLC" "$pid_nc"
    done
    pkill -P $$ -x sleep 2>/dev/null
    sleep 1

    local connexions; connexions=$(compter ' CONNECT$' valgrind)
    local refus; refus=$(compter 'BUSY refuse' valgrind)
    kill -INT "$PID_valgrind"
    wait "$PID_valgrind"
    local rc=$?

    local log="$d/valgrind.log"
    grep -E '^==[0-9]+==' "$d/stderr.log" >"$log"
    local fuites="?" fds="?" erreurs="?"
    if grep -q 'All heap blocks were freed -- no leaks are possible' "$log"; then
        fuites="0 octet (All heap blocks were freed)"
    else
        fuites=$(grep -E 'definitely lost:|indirectly lost:|possibly lost:' "$log" | sed 's/==[0-9]*== *//' | tr '\n' ' ')
    fi
    fds=$(grep -E 'FILE DESCRIPTORS:' "$log" | sed 's/==[0-9]*== *//')
    # Descripteurs ouverts PAR LE SERVEUR = total - std - herites du parent.
    # Un environnement (ex. runner GitHub Actions) peut transmettre des
    # descripteurs au processus lance : Valgrind les marque
    # "<inherited from parent>" ; ils ne sont ni ouverts ni fuites par le
    # serveur. Une socket client oubliee apparaitrait comme "AF_INET socket".
    local fd_total fd_std fd_herites fd_serveur
    fd_total=$(sed -nE 's/.*FILE DESCRIPTORS: ([0-9]+) open.*/\1/p' "$log")
    fd_std=$(sed -nE 's/.*FILE DESCRIPTORS: [0-9]+ open \(([0-9]+) std\).*/\1/p' "$log")
    fd_herites=$(awk '/Open file descriptor [0-9]+:/ { match($0, /descriptor [0-9]+/); n = substr($0, RSTART + 11, RLENGTH - 11) + 0 }
                      /<inherited from parent>/ && n > 2 { c++ } END { print c + 0 }' "$log")
    fd_serveur=$(( ${fd_total:-999} - ${fd_std:-0} - fd_herites ))
    fds="$fds ($fd_herites herite(s) de l'environnement, $fd_serveur ouvert(s) par le serveur)"
    erreurs=$(grep -E 'ERROR SUMMARY:' "$log" | sed 's/==[0-9]*== *//')

    {
        echo "# Sortie Valgrind du test T10 (generee par tests/scenario.sh)"
        echo "# Commande : valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes ./serveur $PORT_T10 4"
        echo "# 20 connexions : 8 nominales, 6 simultanees (dont 2 BUSY), 3 en erreur, 3 coupures brutales"
        echo "# Connexions acceptees : $connexions ; refus BUSY : $refus ; code de sortie : $rc"
        echo "# Date : $(date '+%Y-%m-%dT%H:%M:%S') ; $(valgrind --version)"
        echo
        cat "$log"
    } >"$RACINE/tests/valgrind.txt"

    OBTENU="$((connexions + refus)) connexions ($connexions acceptees, $refus BUSY) ; fuites : $fuites ; $fds ; $erreurs ; code $rc"
    grep -q 'All heap blocks were freed\|definitely lost: 0 bytes' "$log" \
        && grep -q 'ERROR SUMMARY: 0 errors' "$log" \
        && [ "$fd_serveur" -eq 0 ] \
        && [ $((connexions + refus)) -eq 20 ] && [ "$rc" -eq 0 ]
}

# =============================================================================
#  Tests complémentaires
# =============================================================================

# Une ligne -> réponse attendue exacte (2e ligne de la session).
reponse_de() { nc_envoyer "$1" | sed -n 2p; }

c_ligne_vide()   { OBTENU=$(reponse_de '\n'); [ "$OBTENU" = "ERR 400 UNKNOWN_CMD" ]; }
c_niveau()       { OBTENU=$(reponse_de 'ALERT DEBUG ids-01 msg\n'); [ "$OBTENU" = "ERR 400 BAD_LEVEL" ]; }
c_source()       { OBTENU=$(reponse_de 'ALERT INFO ids/01 msg\n'); [ "$OBTENU" = "ERR 400 BAD_SOURCE" ]; }
c_manquant()     {
    local a b c
    a=$(reponse_de 'ALERT\n'); b=$(reponse_de 'ALERT INFO\n'); c=$(reponse_de 'ALERT INFO ids-01\n')
    OBTENU="ALERT -> $a | ALERT INFO -> $b | ALERT INFO ids-01 -> $c"
    [ "$a" = "ERR 400 MISSING_ARG" ] && [ "$b" = "ERR 400 MISSING_ARG" ] && [ "$c" = "ERR 400 MISSING_ARG" ]
}
c_en_trop()      {
    local a b; a=$(reponse_de 'STATS tout\n'); b=$(reponse_de 'QUIT maintenant\n')
    OBTENU="STATS tout -> $a | QUIT maintenant -> $b"
    [ "$a" = "ERR 400 TOO_MANY_ARGS" ] && [ "$b" = "ERR 400 TOO_MANY_ARGS" ]
}
c_source_longue() {
    local s32 s33 a b
    s32=$(printf 'a%.0s' $(seq 1 32)); s33="${s32}b"
    a=$(reponse_de "ALERT INFO $s32 ok\n"); b=$(reponse_de "ALERT INFO $s33 ko\n")
    OBTENU="source 32 car. -> $a | source 33 car. -> $b"
    printf '%s' "$a" | grep -Eq '^OK [0-9]+$' && [ "$b" = "ERR 400 BAD_SOURCE" ]
}
c_octet_nul()    {
    local r; r=$(nc_envoyer 'STA\0TS\nSTATS\n')
    OBTENU="$(printf '%s' "$r" | sed -n '2,3p')"
    [ "$(printf '%s\n' "$r" | sed -n 2p)" = "ERR 400 BAD_CHAR" ] \
        && printf '%s\n' "$r" | sed -n 3p | grep -q '^STATS '
}
c_crlf()         { OBTENU=$(reponse_de 'STATS\r\n'); printf '%s' "$OBTENU" | grep -q '^STATS total='; }

c_limites() {
    # Ligne de 255 octets + '\n' = 256 = MAX_LIGNE : acceptée.
    # Ligne de 256 octets + '\n' = 257 : refusée.
    local base="ALERT INFO limite "
    local m255 m256
    m255=$(head -c $((255 - ${#base})) /dev/zero | tr '\0' 'x')
    m256="${m255}x"
    local a b c
    a=$(reponse_de "${base}${m255}\n")
    b=$(reponse_de "${base}${m256}\n")
    c=$(reponse_de "${base}${m255:1}\r\n")      # 254 + \r\n = 256 octets
    OBTENU="255+LF -> $a | 256+LF -> $b | 254+CRLF -> $c"
    printf '%s' "$a" | grep -Eq '^OK [0-9]+$' && [ "$b" = "ERR 413 LINE_TOO_LONG" ] \
        && printf '%s' "$c" | grep -Eq '^OK [0-9]+$'
}

c_groupees() {
    # Trois commandes dans un seul segment TCP (un seul printf).
    local r; r=$(nc_envoyer 'STATS\nFOO\nSTATS\n')
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    [ "$(printf '%s\n' "$r" | grep -c '^STATS ')" -eq 2 ] \
        && [ "$(printf '%s\n' "$r" | sed -n 3p)" = "ERR 400 UNKNOWN_CMD" ]
}

c_frag_client() {
    # Client C en mode fragmenté : 1 octet à la fois, 100 ms entre morceaux.
    local r
    r=$(printf 'ALERT INFO frag-c fragmente octet par octet\nSTATS\n' \
        | timeout 30 "$CLIENT" "$HOTE" "$PORT" -frag 1 2>/dev/null)
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    printf '%s\n' "$r" | sed -n 2p | grep -Eq '^OK [0-9]+$' \
        && printf '%s\n' "$r" | sed -n 3p | grep -q '^STATS '
}

c_frag_morceaux() {
    # Une commande coupée en 4 morceaux, plus deux commandes collées.
    local r
    r=$( (printf 'AL'; sleep 0.3; printf 'ERT WA'; sleep 0.3; printf 'RN multi-frag mes'; \
          sleep 0.3; printf 'sage\nSTA'; sleep 0.3; printf 'TS\nQUIT\n') \
         | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$PORT")
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    printf '%s\n' "$r" | sed -n 2p | grep -Eq '^OK [0-9]+$' \
        && printf '%s\n' "$r" | sed -n 3p | grep -q '^STATS ' \
        && [ "$(printf '%s\n' "$r" | sed -n 4p)" = "BYE" ]
}

c_t5_100k() {
    local r
    r=$( (head -c 100000 /dev/zero | tr '\0' 'Z'; printf '\nSTATS\n') \
         | timeout 20 nc "${NC_FIN[@]}" "$HOTE" "$PORT")
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    [ "$(printf '%s\n' "$r" | sed -n 2p)" = "ERR 413 LINE_TOO_LONG" ] \
        && printf '%s\n' "$r" | sed -n 3p | grep -q '^STATS '
}

c_trois_depassements() {
    local longue; longue=$(head -c 500 /dev/zero | tr '\0' 'L')
    local avant; avant=$(compter 'fermeture : 3 lignes trop longues' principal)
    local r; r=$(nc_envoyer "${longue}\n${longue}\n${longue}\nSTATS\n")
    local apres; apres=$(compter 'fermeture : 3 lignes trop longues' principal)
    OBTENU="$(printf '%s' "$r" | grep -c '^ERR 413') x ERR 413, STATS apres : $(printf '%s\n' "$r" | grep -c '^STATS') reponse ; journal : $avant -> $apres"
    [ "$(printf '%s\n' "$r" | grep -c '^ERR 413 LINE_TOO_LONG$')" -eq 3 ] \
        && ! printf '%s\n' "$r" | grep -q '^STATS' && [ "$apres" -gt "$avant" ]
}

c_journal_injection() {
    # Tentative de fausse entrée : \r puis une ligne de journal forgée + ESC.
    nc_envoyer 'ALERT CRIT inject-01 debut\r2026-01-01T00:00:00 [INFO] s=0 FAUSSE-ENTREE\033[31m\n' >/dev/null
    local l; l=$(grep 'source=inject-01' "$TRAVAIL/principal/soc.log")
    OBTENU="$l"
    printf '%s' "$l" | grep -q 'debut\\x0d2026-01-01T00:00:00 \[INFO\] s=0 FAUSSE-ENTREE\\x1b\[31m' \
        && ! grep -q '^2026-01-01T00:00:00' "$TRAVAIL/principal/soc.log" \
        && ! LC_ALL=C grep -q $'\r\|\x1b' "$TRAVAIL/principal/soc.log"
}

c_sigpipe() {
    # Le serveur doit ÉCRIRE sur une connexion que le client a abandonnée.
    # Linux n'envoie SIGPIPE que si send() échoue avec EPIPE, c'est-à-dire
    # quand le serveur a DÉJÀ reçu le FIN du client (état CLOSE_WAIT) puis
    # reçoit un RST. Scénario déterministe :
    #  1. 10 alertes longues, pour que chaque "LAST 10" produise ~2,9 Ko ;
    #  2. nc -N envoie 5 000 "LAST 10" puis son FIN (shutdown) ;
    #  3. la sortie de nc va dans "sleep 3", qui ne lit jamais : les tampons
    #     se remplissent, le serveur se bloque dans send() (CLOSE_WAIT) ;
    #  4. sleep se termine, nc meurt (SIGPIPE sur sa sortie), sa socket
    #     pleine de données non lues est fermée par un RST ;
    #  5. le send() suivant du serveur échoue avec EPIPE.
    # Sans la protection EX-09, ce SIGPIPE tue tout le serveur.
    local long; long=$(head -c 230 /dev/zero | tr '\0' 'P')
    local i lot=""
    for i in $(seq 1 10); do lot+="ALERT INFO sigpipe-$i ${long}\n"; done
    nc_envoyer "$lot" >/dev/null
    local avant; avant=$(compter 'send errno=32' principal)
    for i in $(seq 1 5000); do printf 'LAST 10\n'; done \
        | timeout 15 nc "${NC_FIN[@]}" "$HOTE" "$PORT" 2>/dev/null | sleep 3
    sleep 1
    local apres; apres=$(compter 'send errno=32' principal)
    local vivant=non; kill -0 "$PID_principal" 2>/dev/null && vivant=oui
    local ok; ok=$(reponse_de 'STATS\n')
    OBTENU="serveur vivant : $vivant ; send() en echec EPIPE (errno=32) journalises : $avant -> $apres ; STATS ensuite : $ok"
    [ "$vivant" = oui ] && [ "$apres" -gt "$avant" ] && printf '%s' "$ok" | grep -q '^STATS '
}

c_args_serveur() {
    local d="$TRAVAIL/args"; mkdir -p "$d"
    local cas=("80" "70000" "abc" "7000x" "-7000" "7000 0" "7000 abc" "7000 2000" "7000 4 5" "7000 4 1 9")
    local res="" ok=1 a
    for a in "${cas[@]}"; do
        # shellcheck disable=SC2086
        (cd "$d" && timeout 3 "$SERVEUR" $a >/dev/null 2>&1)
        local rc=$?
        res+="[$a]=$rc "
        [ "$rc" -eq 1 ] || ok=0
    done
    OBTENU="codes de sortie : $res"
    [ "$ok" -eq 1 ] && [ ! -e "$d/soc.log" ]
}

c_args_client() {
    local cas=("" "127.0.0.1" "127.0.0.1 abc" "127.0.0.1 0" "999.1.1.1 7000" "127.0.0.1 $PORT -frag 0" "127.0.0.1 $PORT -frag" "127.0.0.1 $PORT -x 2")
    local res="" ok=1 a
    for a in "${cas[@]}"; do
        # shellcheck disable=SC2086
        timeout 3 "$CLIENT" $a </dev/null >/dev/null 2>&1
        local rc=$?
        res+="[$a]=$rc "
        [ "$rc" -eq 1 ] || ok=0
    done
    OBTENU="codes de sortie : $res"
    [ "$ok" -eq 1 ]
}

c_places_recuperees() {
    # Après T6/T7/T9, toutes les places sont rendues : 4 sessions simultanées
    # doivent être acceptées, et aucun descripteur client ne doit rester.
    local d="$TRAVAIL/places"; mkdir -p "$d"
    local i pids=()
    for i in 1 2 3 4; do
        (sleep 1; printf 'QUIT\n') | timeout 10 nc "${NC_FIN[@]}" "$HOTE" "$PORT" >"$d/p$i" &
        pids+=($!)
    done
    wait "${pids[@]}"
    sleep 0.3
    local busy; busy=$(cat "$d"/p* | grep -c '^BUSY')
    local bye; bye=$(cat "$d"/p* | grep -c '^BYE')
    local sockets; sockets=$(ls -l "/proc/$PID_principal/fd" 2>/dev/null | grep -c 'socket:')
    OBTENU="4 sessions simultanees : $bye BYE, $busy BUSY ; sockets ouvertes par le serveur au repos : $sockets (ecoute seule)"
    [ "$bye" -eq 4 ] && [ "$busy" -eq 0 ] && [ "$sockets" -eq 1 ]
}

# =============================================================================
#  Bonus
# =============================================================================

b_last() {
    nc_envoyer 'ALERT INFO last-a premier\nALERT WARN last-b deuxieme\nALERT CRIT last-c troisieme\n' >/dev/null
    local r; r=$(nc_envoyer 'LAST 3\nLAST 0\n')
    OBTENU="$(printf '%s' "$r" | sed 1d)"
    printf '%s\n' "$r" | sed -n 2p | grep -q ' INFO last-a .* premier$' \
        && printf '%s\n' "$r" | sed -n 4p | grep -q ' CRIT last-c .* troisieme$' \
        && [ "$(printf '%s\n' "$r" | sed -n 5p)" = "END" ] \
        && [ "$(printf '%s\n' "$r" | sed -n 6p)" = "ERR 400 BAD_ARG" ]
}

b_limite_ip() {
    demarrer_serveur limite_ip "$PORT_IP" 10 2 || { OBTENU="demarrage impossible"; return 1; }
    local d="$TRAVAIL/limite_ip" i pids=()
    for i in 1 2 3; do
        sleep 2 | timeout 10 nc "${NC_FIN[@]}" "$HOTE" "$PORT_IP" >"$d/c$i" &
        pids+=($!)
        sleep 0.3
    done
    wait "${pids[@]}"
    local busy; busy=$(cat "$d"/c* | grep -c '^BUSY$')
    kill -INT "$PID_limite_ip"; wait "$PID_limite_ip"
    OBTENU="max_clients=10, max_par_ip=2, 3 connexions depuis 127.0.0.1 : $busy BUSY ; journal : $(grep -c 'limite par IP' "$d/soc.log") refus 'limite par IP'"
    [ "$busy" -eq 1 ] && grep -q 'BUSY refuse (limite par IP)' "$d/soc.log"
}

b_sigint() {
    # Une session est ouverte au moment du SIGINT : le serveur n'accepte plus
    # rien mais attend la fin de cette session avant de s'arrêter.
    (sleep 2; printf 'QUIT\n') | timeout 10 nc "${NC_FIN[@]}" "$HOTE" "$PORT" >/dev/null &
    local pid_session=$!
    sleep 0.5
    kill -INT "$PID_principal"
    sleep 0.5
    local attend=non; kill -0 "$PID_principal" 2>/dev/null && attend=oui
    local refuse=non
    nc_envoyer 'STATS\n' | grep -q STATS || refuse=oui
    wait "$pid_session"
    wait "$PID_principal"
    local rc=$?
    OBTENU="attend la session en cours : $attend ; nouvelle connexion refusee : $refuse ; code de sortie : $rc ; $(grep -c 'SHUTDOWN\|STOP' "$TRAVAIL/principal/soc.log") lignes SHUTDOWN/STOP"
    [ "$attend" = oui ] && [ "$refuse" = oui ] && [ "$rc" -eq 0 ] \
        && grep -q 'STOP : toutes les sessions sont terminees' "$TRAVAIL/principal/soc.log"
}

# =============================================================================
#  Déroulé
# =============================================================================
echo "${G}SOC-Collect - recette automatisee${N}"
echo "Date      : $(date '+%Y-%m-%dT%H:%M:%S')"
echo "Systeme   : $(uname -srm)"
echo "Serveur   : $SERVEUR"
echo "netcat    : option de fermeture ${NC_FIN[*]}"
echo "Ports     : principal $PORT (max_clients=4), T8 $PORT_T8, T10 $PORT_T10, bonus IP $PORT_IP"

if [ "$SEULEMENT" = "T10" ]; then
    lancer T10 "Fuites memoire et descripteurs (Valgrind)" \
        "20 connexions sous valgrind --leak-check=full --track-fds=yes, puis SIGINT" \
        "0 octet perdu, aucun descripteur ouvert par le serveur ne reste ouvert" t10
else
    demarrer_serveur principal "$PORT" 4 || { echo "Serveur principal : demarrage impossible" >&2; exit 2; }
    [ "$RAPIDE" = 1 ] || t8_demarrer

    lancer T1  "Banniere" "nc $HOTE $PORT" "HELLO SOC-Collect v1" t1
    lancer T2  "Commande nominale" "ALERT WARN ids-01 Scan de ports sur 10.0.0.5" "OK <id> + ligne ALERT dans soc.log" t2
    lancer T3  "Commande inconnue" "printf 'FOO\\nSTATS\\n'" "ERR 400 UNKNOWN_CMD, session maintenue (STATS repond)" t3
    lancer T4  "Fragmentation TCP" "(printf 'STA'; sleep 1; printf 'TS\\n') | nc" "Une seule reponse STATS, aucune erreur" t4
    lancer T5  "Ligne trop longue" "1 000 caracteres puis \\n, puis STATS" "ERR 413 LINE_TOO_LONG, puis STATS fonctionne" t5
    lancer T6  "Saturation" "max_clients=4 ; 6 nc en arriere-plan + client C" "Exactement 2 BUSY, 5 threads, client code 2, actifs revient a 1" t6
    lancer T7  "Concurrence metier" "4 sondes envoient 100 ALERT chacune au meme instant" "400 OK, 400 id distincts, STATS +400" t7
    lancer T9  "Deconnexion brutale" "Ctrl+C (SIGINT) sur un nc connecte" "Pas de plantage, DISCONNECT journalise" t9

    lancer C01 "Ligne vide" "printf '\\n'" "ERR 400 UNKNOWN_CMD" c_ligne_vide
    lancer C02 "Niveau invalide" "ALERT DEBUG ids-01 msg" "ERR 400 BAD_LEVEL" c_niveau
    lancer C03 "Source invalide" "ALERT INFO ids/01 msg" "ERR 400 BAD_SOURCE" c_source
    lancer C04 "Arguments manquants" "ALERT / ALERT INFO / ALERT INFO ids-01" "ERR 400 MISSING_ARG (x3)" c_manquant
    lancer C05 "Arguments en trop" "STATS tout / QUIT maintenant" "ERR 400 TOO_MANY_ARGS (x2)" c_en_trop
    lancer C06 "Longueur de la source" "source de 32 puis 33 caracteres" "OK puis ERR 400 BAD_SOURCE" c_source_longue
    lancer C07 "Octet nul" "printf 'STA\\0TS\\nSTATS\\n'" "ERR 400 BAD_CHAR puis STATS" c_octet_nul
    lancer C08 "Fin de ligne CRLF" "printf 'STATS\\r\\n'" "STATS ... (le \\r final est ignore)" c_crlf
    lancer C09 "Limites exactes de MAX_LIGNE" "lignes de 256 et 257 octets, \\n compris" "OK / ERR 413 / OK (CRLF)" c_limites
    lancer C10 "Commandes groupees" "printf 'STATS\\nFOO\\nSTATS\\n' (un seul envoi)" "STATS, ERR 400 UNKNOWN_CMD, STATS" c_groupees
    lancer C11 "Client C -frag 1" "./client $HOTE $PORT -frag 1" "OK <id> puis STATS" c_frag_client
    lancer C12 "Fragmentation en plusieurs morceaux" "ALERT coupee en 4 morceaux, puis STATS et QUIT colles" "OK, STATS, BYE" c_frag_morceaux
    lancer C13 "Ligne de 100 000 octets" "100 000 octets puis \\n, puis STATS" "ERR 413 LINE_TOO_LONG puis STATS (resynchronisation)" c_t5_100k
    lancer C14 "Trois depassements" "3 lignes de 500 octets puis STATS" "3 x ERR 413, connexion fermee, STATS non traite, journalise" c_trois_depassements
    lancer C15 "Falsification du journal" "message contenant \\r + fausse ligne de journal + ESC" "Caracteres neutralises en \\xNN, aucune fausse ligne" c_journal_injection
    lancer C16 "Deconnexion pendant un envoi (SIGPIPE)" "5 000 LAST 10 puis FIN, client tue pendant que le serveur ecrit" "send() -> EPIPE journalise (errno=32), serveur vivant" c_sigpipe
    lancer C17 "Places et descripteurs recuperes" "4 sessions simultanees apres tous les tests" "4 BYE, 0 BUSY, 1 seule socket (ecoute) au repos" c_places_recuperees
    lancer C18 "Arguments du serveur" "port 80, 70000, abc, max 0, max 2000, trop d'arguments..." "Code 1 + usage, aucun journal cree" c_args_serveur
    lancer C19 "Arguments du client" "sans argument, port invalide, IP invalide, -frag 0..." "Code 1 + usage" c_args_client

    lancer B1  "Bonus LAST <k>" "3 ALERT puis LAST 3 et LAST 0" "3 lignes de la plus ancienne a la plus recente, END, ERR 400 BAD_ARG" b_last
    lancer B2  "Bonus limite par IP" "serveur 10 clients / 2 par IP, 3 connexions locales" "1 BUSY (limite par IP) journalise" b_limite_ip

    lancer T8  "Inactivite" "connexion sans rien envoyer (serveur dedie)" "ERR 408 TIMEOUT apres 60 s, DISCONNECT journalise" t8

    lancer B3  "Bonus arret propre (SIGINT)" "SIGINT pendant une session ouverte" "Plus d'accept, attente de la session, sortie code 0" b_sigint

    # Extrait du journal pour le rendu (sans les 400 alertes en masse de T7).
    # Uniquement en recette complète : une recette --rapide (ex. sous TSan)
    # n'écrase pas la preuve officielle.
    if [ -z "$SEULEMENT" ] && [ "$RAPIDE" = 0 ]; then
        grep -v 'source=t7-sonde' "$TRAVAIL/principal/soc.log" >"$RACINE/tests/extrait_soc.log"
        cat "$TRAVAIL/inactivite/soc.log" >>"$RACINE/tests/extrait_soc.log"
    fi

    lancer T10 "Fuites memoire et descripteurs (Valgrind)" \
        "20 connexions sous valgrind --leak-check=full --track-fds=yes, puis SIGINT" \
        "0 octet perdu, aucun descripteur ouvert par le serveur ne reste ouvert" t10
fi

echo "$LIGNE"
TOTAL=$((NB_PASS + NB_FAIL + NB_SKIP))
echo "${G}Bilan${N} : $TOTAL tests  |  ${V}PASS $NB_PASS${N}  |  ${R}FAIL $NB_FAIL${N}  |  ${J}SKIP $NB_SKIP${N}"
[ "$NB_FAIL" -eq 0 ]
