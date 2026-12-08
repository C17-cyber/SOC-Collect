#!/usr/bin/env bash
# =============================================================================
#  tests/socle_reseau.sh — Tests de non-régression du SOCLE RÉSEAU
#  Responsable : Marwan — lancé par `make test-socle`
#
#  Vérifie uniquement le périmètre réseau (serveur.c, net_util.c) :
#  bannière, flux TCP, lignes trop longues, MAX_CLIENTS / BUSY, limite par
#  IP, déconnexions, EPIPE/SIGPIPE, inactivité, ressources, arrêt propre.
#  Les assertions ne dépendent PAS du contenu des réponses métier : le script
#  reste valable avec les stubs comme avec protocole.c / journal.c réels.
#
#  Ce n'est PAS la recette officielle T1..T10 (tests/scenario.sh, Joseph).
#
#  Usage : bash tests/socle_reseau.sh [--rapide] [--sans-valgrind] [--seulement ID]
#    --rapide         saute R11 (inactivité, 60 s) : résultat SKIP
#    --sans-valgrind  saute R14 (Valgrind)         : résultat SKIP
#  Variables : SERVEUR (binaire, défaut ./serveur), PREFIXE_SERVEUR (ex.
#  "setarch -R" pour TSan), PORT (défaut 7200, utilise PORT..PORT+9).
#  Ne lancer que sur 127.0.0.1 : le script démarre ses propres serveurs.
# =============================================================================
set -u

RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SERVEUR="${SERVEUR:-$RACINE/serveur}"
read -r -a PREFIXE_FIXE <<< "${PREFIXE_SERVEUR:-}"
HOTE=127.0.0.1
PORT="${PORT:-7200}"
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
# bash non interactif lance les tâches de fond avec SIGINT ignoré :
# on rétablit l'action par défaut pour simuler un vrai Ctrl+C.
if env --default-signal=INT true 2>/dev/null; then NC_CTRLC=(env --default-signal=INT); SIG_CTRLC=INT
else NC_CTRLC=(); SIG_CTRLC=TERM; fi

TRAVAIL="$(mktemp -d "${TMPDIR:-/tmp}/soc-collect-socle.XXXXXX")"
PIDS_A_TUER=()
nettoyer() {
    for p in "${PIDS_A_TUER[@]}"; do kill -9 "$p" 2>/dev/null; done
    rm -rf "$TRAVAIL"
}
trap nettoyer EXIT

# Sessions maintenues ouvertes : nc lit une FIFO jamais écrite (ouverte en
# lecture-écriture par le script, donc jamais de fin de fichier). Un seul
# processus par session : le tuer ferme la connexion immédiatement.
FIFO="$TRAVAIL/fifo"; mkfifo "$FIFO"; exec 9<>"$FIFO"

NB_PASS=0; NB_FAIL=0; NB_SKIP=0
PREFIXE=()

# ---------------------------------------------------------------- utilitaires
demarrer_serveur() {      # nom port [max_clients] [max_par_ip]
    local nom="$1"; shift
    local dir="$TRAVAIL/$nom"
    mkdir -p "$dir"
    ( cd "$dir" && exec "${PREFIXE[@]}" "${PREFIXE_FIXE[@]}" "$SERVEUR" "$@" ) \
        </dev/null >"$dir/stdout.log" 2>"$dir/stderr.log" 9>&- &
    local pid=$!
    printf -v "PID_$nom" '%s' "$pid"
    PIDS_A_TUER+=("$pid")
    for _ in $(seq 1 300); do            # prêt : START écrit sur stderr
        grep -q 'START' "$dir/stderr.log" 2>/dev/null && return 0
        kill -0 "$pid" 2>/dev/null || return 1
        sleep 0.1
    done
    return 1
}
journal() { cat "$TRAVAIL/$1/stderr.log"; }
compter() { grep -c -- "$1" "$TRAVAIL/$2/stderr.log"; }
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

# ------------------------------------------------------------------- serveur
P_MAIN=$PORT
demarrer_serveur main "$P_MAIN" 4 || { echo "Demarrage impossible :"; journal main; exit 1; }
# Threads du processus au repos : 1 (main), +1 sous ThreadSanitizer (thread
# interne du runtime, démarré à la première création de thread). On mesure
# donc la référence après une connexion d'échauffement terminée ; les
# assertions sur les threads sont relatives à cette référence.
nb_threads() { ps -o nlwp= -p "$1" | tr -d ' '; }
nc_envoyer "" "$P_MAIN" >/dev/null; sleep 0.5
BASE_THREADS=$(nb_threads "$PID_main")
# Descripteurs de référence : socket d'écoute + descripteurs éventuellement
# hérités du processus parent (un runner CI en transmet). R12 exige que la
# liste au repos soit identique : toute socket client non fermée la change.
liste_fds() { ls "/proc/$1/fd" 2>/dev/null | awk '$1 > 2' | sort -n | tr '
' ' '; }
BASE_FDS=$(liste_fds "$PID_main")

r01() {
    local l; l=$(nc_envoyer "" "$P_MAIN" | head -n 1)
    OBTENU="$l"
    [ "$l" = "HELLO SOC-Collect v1" ]
}
r02() {
    local ok=0 total=0 a
    for a in "80" "70000" "abc" "7000x" "-1" "7000 0" "7000 2000" "7000 4 9"; do
        total=$((total + 1))
        # shellcheck disable=SC2086
        ( cd "$TRAVAIL" && timeout 5 "${PREFIXE_FIXE[@]}" "$SERVEUR" $a >/dev/null 2>&1 ); [ $? -eq 1 ] && ok=$((ok + 1))
    done
    OBTENU="$ok/$total arguments invalides refuses avec le code 1"
    [ "$ok" -eq "$total" ]
}
r03() {
    local n; n=$(nc_envoyer "PING\n" "$P_MAIN" | tail -n +2 | wc -l)
    OBTENU="$n ligne(s) de reponse pour 1 ligne envoyee"
    [ "$n" -eq 1 ]
}
r04() {
    local f="$TRAVAIL/r04" n1 n2
    # (a) une commande coupée en deux envois séparés de 1 s
    { exec 3<>"/dev/tcp/$HOTE/$P_MAIN"; printf 'PI' >&3; sleep 1; printf 'NG\n' >&3
      sleep 0.5; timeout 1 cat <&3 >"$f.a"; exec 3>&-; } 2>/dev/null
    n1=$(tail -n +2 "$f.a" | wc -l)
    # (b) trois commandes dans un seul envoi
    n2=$(nc_envoyer "A\nB\nC\n" "$P_MAIN" | tail -n +2 | wc -l)
    # (c) une commande en 4 morceaux
    { exec 3<>"/dev/tcp/$HOTE/$P_MAIN"; for m in 'P' 'I' 'N' $'G\n'; do printf '%s' "$m" >&3; sleep 0.3; done
      sleep 0.5; timeout 1 cat <&3 >"$f.c"; exec 3>&-; } 2>/dev/null
    local n3; n3=$(tail -n +2 "$f.c" | wc -l)
    OBTENU="coupee en 2 : $n1 reponse ; 3 lignes groupees : $n2 reponses ; 4 morceaux : $n3 reponse"
    [ "$n1" -eq 1 ] && [ "$n2" -eq 3 ] && [ "$n3" -eq 1 ]
}
r05() {
    local long; long=$(head -c 1000 /dev/zero | tr '\0' 'A')
    local tres; tres=$(head -c 100000 /dev/zero | tr '\0' 'B')
    local out; out=$(nc_envoyer "$long\nPING\n" "$P_MAIN" | tail -n +2)
    local out2; out2=$(nc_envoyer "$tres\nPING\n" "$P_MAIN" | tail -n +2)
    local l1 l2 n1 n2
    l1=$(echo "$out" | head -n 1); n1=$(echo "$out" | wc -l)
    l2=$(echo "$out2" | head -n 1); n2=$(echo "$out2" | wc -l)
    OBTENU="1 000 octets : \"$l1\" puis $((n1 - 1)) reponse ; 100 000 octets : \"$l2\" puis $((n2 - 1)) reponse"
    [ "$l1" = "ERR 413 LINE_TOO_LONG" ] && [ "$n1" -eq 2 ] \
        && [ "$l2" = "ERR 413 LINE_TOO_LONG" ] && [ "$n2" -eq 2 ]
}
r06() {
    local long; long=$(head -c 400 /dev/zero | tr '\0' 'C')
    local out; out=$(nc_envoyer "$long\n$long\n$long\nPING\n" "$P_MAIN" | tail -n +2)
    local n413; n413=$(echo "$out" | grep -c '^ERR 413')
    local n; n=$(echo "$out" | wc -l)
    OBTENU="$n413 x ERR 413, $((n - n413)) reponse apres le 3e depassement (connexion fermee)"
    [ "$n413" -eq 3 ] && [ "$n" -eq 3 ]
}
r07() {
    demarrer_serveur sat "$((PORT + 1))" 4 || { OBTENU="demarrage impossible"; return 1; }
    local i pids=() busy=0
    for i in 1 2 3 4; do
        nc "$HOTE" "$((PORT + 1))" <"$FIFO" >"$TRAVAIL/sat/c$i" 2>/dev/null & pids+=($!)
    done
    attendre_compte 'CONNECT' sat 4
    local threads; threads=$(nb_threads "$PID_sat")
    for i in 5 6; do
        nc_envoyer "" "$((PORT + 1))" | grep -q '^BUSY' && busy=$((busy + 1))
    done
    kill "${pids[@]}" 2>/dev/null
    wait "${pids[@]}" 2>/dev/null
    attendre_compte 'DISCONNECT' sat 4
    sleep 0.3
    local apres; apres=$(nb_threads "$PID_sat")
    local nouveau; nouveau=$(nc_envoyer "" "$((PORT + 1))" | head -n 1)
    OBTENU="4 sessions : $threads threads (repos : $BASE_THREADS) ; BUSY recus : $busy/2 ; apres fermeture : $apres thread(s) ; nouvelle connexion : \"$nouveau\""
    [ "$threads" -eq $((BASE_THREADS + 4)) ] && [ "$busy" -eq 2 ] && [ "$apres" -eq "$BASE_THREADS" ]         && [ "$nouveau" = "HELLO SOC-Collect v1" ]
}
r08() {
    demarrer_serveur ip "$((PORT + 2))" 4 2 || { OBTENU="demarrage impossible"; return 1; }
    local pids=() busy
    for i in 1 2; do nc "$HOTE" "$((PORT + 2))" <"$FIFO" >/dev/null 2>&1 & pids+=($!); done
    attendre_compte 'CONNECT' ip 2
    busy=$(nc_envoyer "" "$((PORT + 2))" | head -n 1)
    kill "${pids[@]}" 2>/dev/null; wait "${pids[@]}" 2>/dev/null
    OBTENU="3e connexion depuis 127.0.0.1 avec max_par_ip=2 : \"$busy\""
    [ "$busy" = "BUSY" ]
}
r09() {
    local avant; avant=$(compter 'DISCONNECT' main)
    "${NC_CTRLC[@]}" nc "$HOTE" "$P_MAIN" <"$FIFO" >/dev/null 2>&1 &
    local p=$!
    sleep 0.5
    kill -"$SIG_CTRLC" "$p" 2>/dev/null     # $! = nc (env fait un exec)
    wait "$p" 2>/dev/null
    attendre_compte 'DISCONNECT' main $((avant + 1))
    local apres; apres=$(compter 'DISCONNECT' main)
    OBTENU="nc interrompu par SIG$SIG_CTRLC ; DISCONNECT +$((apres - avant)) ; serveur $(vivant "$PID_main" && echo vivant || echo MORT)"
    vivant "$PID_main" && [ "$apres" -gt "$avant" ]
}
r10() {
    # tests/client_epipe.pl : FIN puis RST pendant que le serveur est bloqué
    # dans send() -> EPIPE (voir l'en-tête du client). Le volume nécessaire
    # dépend des tampons TCP de la machine : on essaie plusieurs paliers et on
    # s'arrête au premier EPIPE.
    command -v perl >/dev/null || { OBTENU="perl absent"; return 77; }
    local avant n essai=""; avant=$(compter 'send errno=32' main)
    for n in 100000 150000 200000 300000; do
        perl "$RACINE/tests/client_epipe.pl" "$P_MAIN" "$n" 1 2>/dev/null
        sleep 0.3
        vivant "$PID_main" || { essai="$n lignes"; break; }   # tué par SIGPIPE
        attendre_compte 'send errno=32' main $((avant + 1)) && { essai="$n lignes"; break; }
    done
    local apres; apres=$(compter 'send errno=32' main)
    sleep 0.3
    OBTENU="send() en EPIPE journalise : $((apres - avant)) (${essai:-aucun palier}) ; serveur $(vivant "$PID_main" && echo vivant || echo MORT)"
    vivant "$PID_main" && [ "$apres" -gt "$avant" ]
}
r11() {
    [ "$RAPIDE" -eq 1 ] && { OBTENU="non execute (--rapide)"; return 77; }
    local t0=$EPOCHREALTIME out
    out=$(timeout 75 nc "$HOTE" "$P_MAIN" </dev/null 2>/dev/null | tail -n +2 | head -n 1)
    local d; d=$(awk -v a="$t0" -v b="$EPOCHREALTIME" 'BEGIN{printf "%.1f", b-a}')
    OBTENU="\"$out\" apres $d s"
    [ "$out" = "ERR 408 TIMEOUT" ] && awk -v d="$d" 'BEGIN{exit !(d >= 59 && d <= 70)}'
}
r12() {
    sleep 0.5
    local fds; fds=$(liste_fds "$PID_main")
    local th; th=$(nb_threads "$PID_main")
    OBTENU="descripteurs hors std au repos : [ $fds] (reference au demarrage : [ $BASE_FDS]) ; $th thread(s) (reference : $BASE_THREADS)"
    [ -n "$BASE_FDS" ] && [ "$fds" = "$BASE_FDS" ] && [ "$th" -eq "$BASE_THREADS" ]
}
r13() {
    demarrer_serveur arret "$((PORT + 3))" 4 || { OBTENU="demarrage impossible"; return 1; }
    nc_envoyer "PING\n" "$((PORT + 3))" >/dev/null
    kill -INT "$PID_arret"
    local rc; timeout 10 tail --pid="$PID_arret" -f /dev/null; wait "$PID_arret"; rc=$?
    OBTENU="code de sortie $rc ; STOP journalise : $(compter 'STOP' arret)"
    [ "$rc" -eq 0 ] && [ "$(compter 'STOP' arret)" -ge 1 ]
}
r14() {
    [ "$SANS_VALGRIND" -eq 1 ] && { OBTENU="non execute (--sans-valgrind)"; return 77; }
    command -v valgrind >/dev/null || { OBTENU="valgrind absent"; return 77; }
    PREFIXE=(valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes)
    demarrer_serveur vg "$((PORT + 4))" 4 || { PREFIXE=(); OBTENU="demarrage impossible"; return 1; }
    PREFIXE=()
    local p=$((PORT + 4)) i pids=()
    for i in 1 2 3 4 5; do nc_envoyer "PING\nA\nB\n" "$p" >/dev/null; done
    for i in 1 2 3 4 5 6; do nc "$HOTE" "$p" <"$FIFO" >/dev/null 2>&1 & pids+=($!); done
    sleep 2; kill "${pids[@]}" 2>/dev/null
    local long; long=$(head -c 400 /dev/zero | tr '\0' 'D')
    nc_envoyer "$long\n$long\n$long\n" "$p" >/dev/null
    for i in 1 2; do
        "${NC_CTRLC[@]}" nc "$HOTE" "$p" <"$FIFO" >/dev/null 2>&1 & local q=$!
        sleep 0.5; kill -"$SIG_CTRLC" "$q" 2>/dev/null; wait "$q" 2>/dev/null
    done
    wait "${pids[@]}" 2>/dev/null
    sleep 1
    kill -INT "$PID_vg"; wait "$PID_vg"; local rc=$?
    local log="$TRAVAIL/vg/valgrind.log"
    grep -E '^==[0-9]+==' "$TRAVAIL/vg/stderr.log" >"$log"
    local tot std her
    tot=$(sed -nE 's/.*FILE DESCRIPTORS: ([0-9]+) open.*/\1/p' "$log")
    std=$(sed -nE 's/.*FILE DESCRIPTORS: [0-9]+ open \(([0-9]+) std\).*/\1/p' "$log")
    her=$(awk '/Open file descriptor [0-9]+:/ { match($0, /descriptor [0-9]+/); n = substr($0, RSTART + 11, RLENGTH - 11) + 0 }
               /<inherited from parent>/ && n > 2 { c++ } END { print c + 0 }' "$log")
    local srv=$(( ${tot:-999} - ${std:-0} - her ))
    local heap; heap=$(grep -oE 'All heap blocks were freed|definitely lost: [0-9,]+ bytes' "$log" | head -n 1)
    local err; err=$(grep -oE 'ERROR SUMMARY: [0-9]+ errors' "$log")
    local alloc; alloc=$(grep -oE '[0-9,]+ allocs, [0-9,]+ frees' "$log")
    OBTENU="$alloc ; $heap ; $srv descripteur(s) ouvert(s) par le serveur ($her herite(s)) ; $err ; code $rc"
    grep -q 'All heap blocks were freed' "$log" && grep -q 'ERROR SUMMARY: 0 errors' "$log" \
        && [ "$srv" -eq 0 ] && [ "$rc" -eq 0 ]
}

echo "Tests du socle reseau SOC-Collect"
echo "Date        : $(date '+%Y-%m-%dT%H:%M:%S')"
echo "Systeme     : $(uname -srm)"
echo "Compilateur : $(gcc --version 2>/dev/null | head -n 1)"
echo "Serveur     : $SERVEUR ${PREFIXE_FIXE[*]}"
echo "Modules     : protocole=$( [ -f "$RACINE/protocole.c" ] && echo reel || echo stub ) journal=$( [ -f "$RACINE/journal.c" ] && echo reel || echo stub )"
echo "------------------------------------------------------------------------"
lancer R01 "Banniere (EX-05)" "HELLO SOC-Collect v1" r01
lancer R02 "Arguments du serveur (EX-01)" "code 1 pour chaque argument invalide" r02
lancer R03 "Appel du contrat traiter_commande" "1 reponse par ligne" r03
lancer R04 "Flux TCP : fragmentation et regroupement (EX-06)" "1, 3 et 1 reponses" r04
lancer R05 "Lignes trop longues et resynchronisation (EX-07)" "ERR 413 puis la ligne suivante est traitee" r05
lancer R06 "3 depassements : fermeture (EX-07)" "3 x ERR 413 puis fermeture" r06
lancer R07 "MAX_CLIENTS, BUSY, threads (EX-03, EX-04)" "repos + 4 threads, 2 BUSY, retour au repos" r07
lancer R08 "Limite par IP (bonus)" "BUSY a la 3e connexion" r08
lancer R09 "Deconnexion brutale type Ctrl+C (EX-12)" "serveur vivant, DISCONNECT journalise" r09
lancer R10 "EPIPE pendant un envoi (EX-09)" "send errno=32 journalise, serveur vivant" r10
lancer R11 "Inactivite (EX-10)" "ERR 408 TIMEOUT apres ~60 s" r11
lancer R12 "Ressources au repos (EX-12)" "descripteurs et threads identiques au demarrage" r12
lancer R13 "Arret propre SIGINT (bonus)" "code 0, STOP journalise" r13
lancer R14 "Memoire et descripteurs sous Valgrind (EX-12)" "0 fuite, 0 erreur, 0 descripteur ouvert" r14
kill -INT "$PID_main" 2>/dev/null
echo "------------------------------------------------------------------------"
echo "Bilan : $((NB_PASS + NB_FAIL + NB_SKIP)) tests  |  PASS $NB_PASS  |  FAIL $NB_FAIL  |  SKIP $NB_SKIP"
[ "$NB_FAIL" -eq 0 ]
