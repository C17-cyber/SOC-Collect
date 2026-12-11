/*
 * tests/test_protocole.c — Tests unitaires du protocole et de l'état
 * partagé, HORS RÉSEAU (sujet, partie 5 : « commandes métier testées hors
 * réseau »). Lancé par `make unit` (puis sous Valgrind), `make unit-tsan`
 * et `make unit-asan`.
 *
 * Le programme appelle directement traiter_commande() et les fonctions de
 * etat.h. Il fournit lui-même serveur_clients_actifs() (normalement dans
 * serveur.c). stderr (copie du journal) est redirigé vers un fichier
 * temporaire, relu par P11 pour vérifier la journalisation des alertes.
 *
 * L'état est global et sans remise à zéro : les tests raisonnent sur des
 * différences de compteurs (avant / après).
 *
 * Sortie : une ligne PASS/FAIL par test, puis un bilan ; code 0 si 0 FAIL.
 */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "etat.h"
#include "journal.h"
#include "protocole.h"

#define NB_ECRIVAINS   8
#define ALERTES_PAR_ECRIVAIN 1000
#define NB_LECTEURS    2

/* ---- Doublure de serveur.c ------------------------------------------------ */
static unsigned g_actifs = 0;
unsigned serveur_clients_actifs(void) { return __atomic_load_n(&g_actifs, __ATOMIC_RELAXED); }

static int g_pass = 0, g_fail = 0, g_fd_sortie = -1;
static char g_err[] = "/tmp/test_protocole.XXXXXX";
static contexte_client_t g_ctx;

/* ------------------------------------------------------------ utilitaires */
static void afficher(const char *s)
{
    size_t reste = strlen(s);
    while (reste > 0) {
        ssize_t w = write(g_fd_sortie, s, reste);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return;
        s += w;
        reste -= (size_t)w;
    }
}

static void resultat(const char *id, const char *titre, int ok, const char *detail)
{
    char l[512];
    char t[256];
    snprintf(t, sizeof t, "[%s] %s", id, titre);
    snprintf(l, sizeof l, "%-64s %s\n", t, ok ? "PASS" : "FAIL");
    afficher(l);
    if (!ok && detail != NULL && detail[0] != '\0') {
        snprintf(l, sizeof l, "      -> %s\n", detail);
        afficher(l);
    }
    if (ok)
        g_pass++;
    else
        g_fail++;
}

/* Exécute une commande ; renvoie l'action, la réponse est dans rep. */
static action_t cmd(const char *ligne, char *rep, size_t taille)
{
    rep[0] = '\0';
    return traiter_commande(&g_ctx, ligne, rep, taille);
}

/* Vérifie « ligne -> réponse attendue, session maintenue ». */
static int attendu(const char *ligne, const char *rep_attendue, char *d, size_t td)
{
    char rep[TAILLE_REPONSE];
    action_t a = cmd(ligne, rep, sizeof rep);
    if (strcmp(rep, rep_attendue) != 0 || a != ACTION_CONTINUER) {
        snprintf(d, td, "\"%s\" -> \"%.*s\" (attendu \"%.*s\")", ligne,
                 (int)strcspn(rep, "\n"), rep, (int)strcspn(rep_attendue, "\n"),
                 rep_attendue);
        return 0;
    }
    return 1;
}

static unsigned long id_de(const char *rep)
{
    unsigned long id = 0;
    char fin = 0;
    if (sscanf(rep, "OK %lu%c", &id, &fin) != 2 || fin != '\n')
        return 0;
    return id;
}

static int compteurs_egaux(const compteurs_t *a, const compteurs_t *b)
{
    return a->total == b->total && a->par_niveau[0] == b->par_niveau[0] &&
           a->par_niveau[1] == b->par_niveau[1] && a->par_niveau[2] == b->par_niveau[2];
}

/* ------------------------------------------------------------------ tests */
static void p00_last_vide(void)
{
    char d[256] = "";
    int ok = attendu("LAST 5", "END\n", d, sizeof d)
          && attendu("STATS", "STATS total=0 info=0 warn=0 crit=0 actifs=0\n", d, sizeof d);
    resultat("P00", "Etat initial : LAST vide, STATS a zero", ok, d);
}

static void p01_alert_niveaux(void)
{
    char d[256] = "", rep[TAILLE_REPONSE];
    compteurs_t avant, apres;
    etat_lire_compteurs(&avant);
    const char *lignes[] = { "ALERT INFO ids-01 scan de ports",
                             "ALERT WARN fw_02 connexion refusee",
                             "ALERT CRIT av-03 malware detecte" };
    unsigned long ids[3];
    int ok = 1;
    for (int i = 0; i < 3 && ok; i++) {
        ok = cmd(lignes[i], rep, sizeof rep) == ACTION_CONTINUER && (ids[i] = id_de(rep)) != 0;
        if (!ok)
            snprintf(d, sizeof d, "\"%s\" -> \"%.100s\"", lignes[i], rep);
    }
    etat_lire_compteurs(&apres);
    ok = ok && ids[1] == ids[0] + 1 && ids[2] == ids[1] + 1
         && apres.total == avant.total + 3
         && apres.par_niveau[NIVEAU_INFO] == avant.par_niveau[NIVEAU_INFO] + 1
         && apres.par_niveau[NIVEAU_WARN] == avant.par_niveau[NIVEAU_WARN] + 1
         && apres.par_niveau[NIVEAU_CRIT] == avant.par_niveau[NIVEAU_CRIT] + 1;
    if (!ok && d[0] == '\0')
        snprintf(d, sizeof d, "ids ou compteurs incoherents");
    resultat("P01", "ALERT INFO/WARN/CRIT : OK <id> sequentiel, compteurs", ok, d);
}

static void p02_alert_invalides(void)
{
    struct { const char *ligne, *rep; } cas[] = {
        { "ALERT",                         "ERR 400 MISSING_ARG\n" },
        { "ALERT INFO",                    "ERR 400 MISSING_ARG\n" },
        { "ALERT INFO ids-01",             "ERR 400 MISSING_ARG\n" },
        { "ALERT INFO ids-01 ",            "ERR 400 MISSING_ARG\n" },
        { "ALERT  INFO ids-01 msg",        "ERR 400 MISSING_ARG\n" },
        { "ALERT INFO  msg",               "ERR 400 MISSING_ARG\n" },
        { "ALERT ",                        "ERR 400 MISSING_ARG\n" },
        { "ALERT FOO ids-01 msg",          "ERR 400 BAD_LEVEL\n" },
        { "ALERT info ids-01 msg",         "ERR 400 BAD_LEVEL\n" },
        { "ALERT INFOS ids-01 msg",        "ERR 400 BAD_LEVEL\n" },
        { "ALERT -1 ids-01 msg",           "ERR 400 BAD_LEVEL\n" },
        { "ALERT INFO source!invalide msg", "ERR 400 BAD_SOURCE\n" },
        { "ALERT INFO ids.01 msg",         "ERR 400 BAD_SOURCE\n" },
        { "ALERT INFO ids\x01 msg",        "ERR 400 BAD_SOURCE\n" },
        { "ALERT INFO \xc3\xa9t\xc3\xa9 msg", "ERR 400 BAD_SOURCE\n" },
    };
    char d[256] = "";
    compteurs_t avant, apres;
    etat_lire_compteurs(&avant);
    int ok = 1;
    for (size_t i = 0; i < sizeof cas / sizeof cas[0] && ok; i++)
        ok = attendu(cas[i].ligne, cas[i].rep, d, sizeof d);
    etat_lire_compteurs(&apres);
    if (ok && !compteurs_egaux(&avant, &apres)) {
        ok = 0;
        snprintf(d, sizeof d, "une alerte invalide a modifie les compteurs");
    }
    resultat("P02", "ALERT invalides (15 cas) : erreur exacte, compteurs intacts", ok, d);
}

static void p03_source_limites(void)
{
    char d[256] = "", rep[TAILLE_REPONSE], l[128];
    const char *s32 = "abcdefghijklmnopqrstuvwxyzABCD-_";   /* 32 car. */
    snprintf(l, sizeof l, "ALERT INFO %s ok", s32);
    int ok = cmd(l, rep, sizeof rep) == ACTION_CONTINUER && id_de(rep) != 0;
    if (!ok)
        snprintf(d, sizeof d, "source de 32 caracteres refusee : %.100s", rep);
    snprintf(l, sizeof l, "ALERT INFO %sX ko", s32);           /* 33 car. */
    ok = ok && attendu(l, "ERR 400 BAD_SOURCE\n", d, sizeof d);
    ok = ok && cmd("ALERT INFO a 1", rep, sizeof rep) == ACTION_CONTINUER && id_de(rep) != 0;
    resultat("P03", "Source : 1 et 32 caracteres acceptes, 33 refuses", ok, d);
}

static void p04_message(void)
{
    char d[256] = "", rep[TAILLE_REPONSE];
    alerte_t a[1];
    int ok = cmd("ALERT WARN ids-01   espaces  conserves \t fin", rep, sizeof rep) == ACTION_CONTINUER
             && id_de(rep) != 0 && etat_dernieres_alertes(a, 1) == 1
             && strcmp(a[0].message, "  espaces  conserves \t fin") == 0
             && strcmp(a[0].source, "ids-01") == 0 && a[0].niveau == NIVEAU_WARN;
    if (!ok)
        snprintf(d, sizeof d, "message stocke : \"%.100s\"", a[0].message);
    /* Message de longueur maximale : 255 - strlen("ALERT INFO s ") octets. */
    char longue[MAX_LIGNE];
    int n = snprintf(longue, sizeof longue, "ALERT INFO s ");
    memset(longue + n, 'M', sizeof longue - 1 - (size_t)n);
    longue[sizeof longue - 1] = '\0';
    ok = ok && cmd(longue, rep, sizeof rep) == ACTION_CONTINUER && id_de(rep) != 0
         && etat_dernieres_alertes(a, 1) == 1 && strlen(a[0].message) == MAX_LIGNE - 1 - (size_t)n;
    if (!ok && d[0] == '\0')
        snprintf(d, sizeof d, "message de longueur maximale mal stocke");
    resultat("P04", "Message : reste de la ligne, espaces et longueur max", ok, d);
}

static void p05_stats(void)
{
    char d[256] = "", rep[TAILLE_REPONSE], att[160];
    compteurs_t c;
    g_actifs = 3;
    etat_lire_compteurs(&c);
    snprintf(att, sizeof att, "STATS total=%lu info=%lu warn=%lu crit=%lu actifs=3\n",
             c.total, c.par_niveau[0], c.par_niveau[1], c.par_niveau[2]);
    int ok = attendu("STATS", att, d, sizeof d);
    ok = ok && cmd("ALERT CRIT ids-01 x", rep, sizeof rep) == ACTION_CONTINUER;
    snprintf(att, sizeof att, "STATS total=%lu info=%lu warn=%lu crit=%lu actifs=3\n",
             c.total + 1, c.par_niveau[0], c.par_niveau[1], c.par_niveau[2] + 1);
    ok = ok && attendu("STATS", att, d, sizeof d);
    ok = ok && attendu("STATS x", "ERR 400 TOO_MANY_ARGS\n", d, sizeof d)
            && attendu("STATS ", "ERR 400 TOO_MANY_ARGS\n", d, sizeof d);
    etat_lire_compteurs(&c);
    ok = ok && c.total == c.par_niveau[0] + c.par_niveau[1] + c.par_niveau[2];
    g_actifs = 0;
    resultat("P05", "STATS avant/apres, format exact, actifs, total = somme", ok, d);
}

static void p06_quit(void)
{
    char d[256] = "", rep[TAILLE_REPONSE];
    int ok = cmd("QUIT", rep, sizeof rep) == ACTION_FERMER && strcmp(rep, "BYE\n") == 0;
    if (!ok)
        snprintf(d, sizeof d, "QUIT -> \"%.100s\"", rep);
    ok = ok && attendu("QUIT maintenant", "ERR 400 TOO_MANY_ARGS\n", d, sizeof d)
            && attendu("QUIT ", "ERR 400 TOO_MANY_ARGS\n", d, sizeof d);
    resultat("P06", "QUIT : BYE + fermeture ; argument en trop refuse", ok, d);
}

static void p07_last(void)
{
    char d[256] = "", rep[TAILLE_REPONSE];
    unsigned long ids[12];
    int ok = 1;
    for (int i = 0; i < 12 && ok; i++) {
        char l[64];
        snprintf(l, sizeof l, "ALERT %s last-%d alerte %d", i % 3 == 0 ? "INFO" : i % 3 == 1 ? "WARN" : "CRIT", i, i);
        ok = cmd(l, rep, sizeof rep) == ACTION_CONTINUER && (ids[i] = id_de(rep)) != 0;
    }
    /* LAST 1, 3, 10 : les k dernières, de la plus ancienne à la plus récente. */
    int ks[] = { 1, 3, 10 };
    for (size_t j = 0; j < 3 && ok; j++) {
        char l[16], att[TAILLE_REPONSE] = "";
        snprintf(l, sizeof l, "LAST %d", ks[j]);
        size_t off = 0;
        for (int i = 12 - ks[j]; i < 12; i++)
            off += (size_t)snprintf(att + off, sizeof att - off, "%lu %s last-%d alerte %d\n", ids[i],
                                    i % 3 == 0 ? "INFO" : i % 3 == 1 ? "WARN" : "CRIT", i, i);
        snprintf(att + off, sizeof att - off, "END\n");
        ok = attendu(l, att, d, sizeof d);
    }
    struct { const char *l; const char *r; } inval[] = {
        { "LAST", "ERR 400 MISSING_ARG\n" },   { "LAST ", "ERR 400 MISSING_ARG\n" },
        { "LAST 0", "ERR 400 BAD_ARG\n" },     { "LAST 11", "ERR 400 BAD_ARG\n" },
        { "LAST -1", "ERR 400 BAD_ARG\n" },    { "LAST abc", "ERR 400 BAD_ARG\n" },
        { "LAST 3abc", "ERR 400 BAD_ARG\n" },  { "LAST +3", "ERR 400 BAD_ARG\n" },
        { "LAST 99999999999999999999", "ERR 400 BAD_ARG\n" },
        { "LAST 3 4", "ERR 400 TOO_MANY_ARGS\n" }, { "LAST  3", "ERR 400 MISSING_ARG\n" },
    };
    for (size_t i = 0; i < sizeof inval / sizeof inval[0] && ok; i++)
        ok = attendu(inval[i].l, inval[i].r, d, sizeof d);
    resultat("P07", "LAST 1/3/10 (ordre, contenu) + 11 k invalides", ok, d);
}

static void p08_last_controle(void)
{
    char d[256] = "", rep[TAILLE_REPONSE];
    /* "\x01" "c" : séparés, sinon "\x01c" serait lu comme l'octet 0x1c. */
    int ok = cmd("ALERT INFO ids-01 a\x1b[2Jb\x7f\x01" "c", rep, sizeof rep) == ACTION_CONTINUER;
    unsigned long id = id_de(rep);
    char att[128];
    snprintf(att, sizeof att, "%lu INFO ids-01 a?[2Jb??c\nEND\n", id);
    ok = ok && id != 0 && attendu("LAST 1", att, d, sizeof d);
    resultat("P08", "LAST : octets de controle rendus en '?'", ok, d);
}

static void p09_inconnues(void)
{
    const char *cas[] = { "", "FOO", "alert INFO ids-01 x", "stats", "Quit", "STATSX",
                          " STATS", "ALERTINFO", "PING", "QUIT\tx", "LASTE 3" };
    char d[256] = "";
    compteurs_t avant, apres;
    etat_lire_compteurs(&avant);
    int ok = 1;
    for (size_t i = 0; i < sizeof cas / sizeof cas[0] && ok; i++)
        ok = attendu(cas[i], "ERR 400 UNKNOWN_CMD\n", d, sizeof d);
    etat_lire_compteurs(&apres);
    ok = ok && compteurs_egaux(&avant, &apres);
    resultat("P09", "Commandes inconnues / casse (11 cas) : UNKNOWN_CMD", ok, d);
}

static void p10_petit_tampon(void)
{
    char d[256] = "";
    char tampon[64];
    /* Tampon de 8 octets : même ERR 500 ne tient pas -> chaîne vide, et
     * aucun octet écrit au-delà (garde à 0x5a). */
    memset(tampon, 0x5a, sizeof tampon);
    traiter_commande(&g_ctx, "STATS", tampon, 8);
    int ok = strlen(tampon) < 8;
    for (size_t i = 8; i < sizeof tampon; i++)
        ok = ok && tampon[i] == 0x5a;
    memset(tampon, 0x5a, sizeof tampon);
    traiter_commande(&g_ctx, "STATS", tampon, 20);
    ok = ok && strcmp(tampon, "ERR 500 INTERNAL\n") == 0 && tampon[20] == 0x5a;
    ok = ok && traiter_commande(&g_ctx, "STATS", tampon, 0) == ACTION_FERMER;
    ok = ok && traiter_commande(&g_ctx, NULL, tampon, sizeof tampon) == ACTION_CONTINUER
            && strcmp(tampon, "ERR 400 UNKNOWN_CMD\n") == 0;
    if (!ok)
        snprintf(d, sizeof d, "debordement ou reponse inattendue : \"%s\"", tampon);
    resultat("P10", "Tampon de reponse trop petit : borne respectee", ok, d);
}

static void p11_journal(void)
{
    char d[256] = "", rep[TAILLE_REPONSE];
    cmd("ALERT CRIT sonde_77 intrusion\r\nfausse ligne", rep, sizeof rep);
    unsigned long id = id_de(rep);
    cmd("ALERT NOPE sonde_77 x", rep, sizeof rep);
    fflush(stderr);
    FILE *f = fopen(g_err, "r");
    char *buf = malloc(1 << 20);
    size_t n = (f != NULL && buf != NULL) ? fread(buf, 1, (1 << 20) - 1, f) : 0;
    if (buf != NULL)
        buf[n] = '\0';
    if (f != NULL)
        fclose(f);
    char att[256];
    snprintf(att, sizeof att, " [CRIT] s=42 10.1.2.3:5555 ALERT id=%lu niveau=CRIT source=sonde_77 "
             "message=intrusion\\x0d\\x0afausse ligne\n", id);
    int ok = buf != NULL && id != 0 && strstr(buf, att) != NULL
             && strstr(buf, " [WARN] s=42 10.1.2.3:5555 PROTO ERR 400 BAD_LEVEL\n") != NULL;
    if (!ok)
        snprintf(d, sizeof d, "ligne d'alerte ou d'erreur absente du journal");
    resultat("P11", "Journal : alerte (id, niveau, source, IP:port, message)", ok, d);
    free(buf);
}

/* ------------------------------------------------------------ concurrence */
typedef struct {
    int numero;
    unsigned long ids[ALERTES_PAR_ECRIVAIN];
    unsigned long par_niveau[NB_NIVEAUX];
    int erreurs;
} ecrivain_t;

static volatile int g_fin_ecrivains = 0;

static void *ecrivain(void *arg)
{
    ecrivain_t *e = arg;
    contexte_client_t c = g_ctx;
    c.id_session = 100 + (unsigned long)e->numero;
    char rep[TAILLE_REPONSE], l[64];
    static const char *const nv[] = { "INFO", "WARN", "CRIT" };
    for (int i = 0; i < ALERTES_PAR_ECRIVAIN; i++) {
        int niv = (e->numero + i) % 3;
        snprintf(l, sizeof l, "ALERT %s sonde-%d message %d", nv[niv], e->numero, i);
        traiter_commande(&c, l, rep, sizeof rep);
        e->ids[i] = id_de(rep);
        if (e->ids[i] == 0)
            e->erreurs++;
        e->par_niveau[niv]++;
    }
    return NULL;
}

typedef struct {
    int incoherences;
    long lectures;
    char detail[200];
} lecteur_t;

/* Lit STATS et LAST 10 en boucle pendant les écritures : chaque instantané
 * doit être cohérent (total = somme, croissant ; LAST trié, consécutif). */
static void *lecteur(void *arg)
{
    lecteur_t *r = arg;
    char rep[TAILLE_REPONSE];
    unsigned long dernier_total = 0;
    while (!__atomic_load_n(&g_fin_ecrivains, __ATOMIC_ACQUIRE) || r->lectures < 50) {
        unsigned long t, i, w, c;
        unsigned a;
        traiter_commande(&g_ctx, "STATS", rep, sizeof rep);
        if (sscanf(rep, "STATS total=%lu info=%lu warn=%lu crit=%lu actifs=%u", &t, &i, &w, &c, &a) != 5
            || t != i + w + c || t < dernier_total) {
            r->incoherences++;
            snprintf(r->detail, sizeof r->detail, "STATS incoherent : %.100s", rep);
        }
        dernier_total = t;

        traiter_commande(&g_ctx, "LAST 10", rep, sizeof rep);
        unsigned long prec = 0;
        int lignes = 0, fin_ok = 0;
        char *sauve = NULL;
        for (char *l = strtok_r(rep, "\n", &sauve); l != NULL; l = strtok_r(NULL, "\n", &sauve)) {
            if (strcmp(l, "END") == 0) {
                fin_ok = 1;
                break;
            }
            unsigned long id = strtoul(l, NULL, 10);
            if (id == 0 || (prec != 0 && id != prec + 1)) {
                r->incoherences++;
                snprintf(r->detail, sizeof r->detail, "LAST non consecutif : %lu apres %lu", id, prec);
            }
            prec = id;
            lignes++;
        }
        if (!fin_ok || lignes > 10) {
            r->incoherences++;
            snprintf(r->detail, sizeof r->detail, "LAST : %d lignes, END %s", lignes, fin_ok ? "present" : "absent");
        }
        r->lectures++;
        /* Pause de 50 µs : sans elle, sous Valgrind (un seul thread exécuté
         * à la fois), les lecteurs affament les écrivains. */
        struct timespec pause = { 0, 50000 };
        nanosleep(&pause, NULL);
    }
    return NULL;
}

static int comparer_ul(const void *a, const void *b)
{
    unsigned long x = *(const unsigned long *)a, y = *(const unsigned long *)b;
    return (x > y) - (x < y);
}

static void p12_concurrence(void)
{
    char d[256] = "";
    static ecrivain_t e[NB_ECRIVAINS];
    lecteur_t r[NB_LECTEURS];
    pthread_t te[NB_ECRIVAINS], tr[NB_LECTEURS];
    compteurs_t avant, apres;
    memset(r, 0, sizeof r);
    etat_lire_compteurs(&avant);

    int ok = 1;
    for (int i = 0; i < NB_LECTEURS; i++)
        ok = ok && pthread_create(&tr[i], NULL, lecteur, &r[i]) == 0;
    for (int i = 0; i < NB_ECRIVAINS; i++) {
        memset(&e[i], 0, sizeof e[i]);
        e[i].numero = i;
        ok = ok && pthread_create(&te[i], NULL, ecrivain, &e[i]) == 0;
    }
    if (!ok) {
        resultat("P12", "Concurrence", 0, "pthread_create");
        return;
    }
    for (int i = 0; i < NB_ECRIVAINS; i++)
        pthread_join(te[i], NULL);
    __atomic_store_n(&g_fin_ecrivains, 1, __ATOMIC_RELEASE);
    for (int i = 0; i < NB_LECTEURS; i++)
        pthread_join(tr[i], NULL);
    etat_lire_compteurs(&apres);

    /* Identifiants : tous distincts, et exactement l'intervalle attribué. */
    const size_t total = (size_t)NB_ECRIVAINS * ALERTES_PAR_ECRIVAIN;
    unsigned long *tous = malloc(total * sizeof *tous);
    unsigned long attendu_niv[NB_NIVEAUX] = { 0 };
    int erreurs = 0;
    size_t k = 0;
    for (int i = 0; i < NB_ECRIVAINS; i++) {
        erreurs += e[i].erreurs;
        for (int n = 0; n < NB_NIVEAUX; n++)
            attendu_niv[n] += e[i].par_niveau[n];
        for (int j = 0; j < ALERTES_PAR_ECRIVAIN; j++)
            if (tous != NULL)
                tous[k++] = e[i].ids[j];
    }
    size_t doublons = 0;
    if (tous != NULL) {
        qsort(tous, total, sizeof *tous, comparer_ul);
        for (size_t i = 1; i < total; i++)
            if (tous[i] == tous[i - 1])
                doublons++;
    }
    ok = tous != NULL && erreurs == 0 && doublons == 0
         && tous[0] == avant.total + 1 && tous[total - 1] == avant.total + total
         && apres.total == avant.total + total;
    for (int n = 0; n < NB_NIVEAUX; n++)
        ok = ok && apres.par_niveau[n] == avant.par_niveau[n] + attendu_niv[n];
    if (!ok)
        snprintf(d, sizeof d, "%d erreur(s), %zu doublon(s), total %lu -> %lu", erreurs, doublons,
                 avant.total, apres.total);
    char titre[128];
    snprintf(titre, sizeof titre, "%d threads x %d ALERT : %zu ids distincts, compteurs",
             NB_ECRIVAINS, ALERTES_PAR_ECRIVAIN, total);
    resultat("P12", titre, ok, d);

    int inco = 0;
    long lectures = 0;
    for (int i = 0; i < NB_LECTEURS; i++) {
        inco += r[i].incoherences;
        lectures += r[i].lectures;
        if (r[i].incoherences > 0)
            snprintf(d, sizeof d, "%s", r[i].detail);
    }
    snprintf(titre, sizeof titre, "STATS + LAST simultanes : %ld lectures coherentes", lectures);
    resultat("P13", titre, inco == 0, d);
    free(tous);
}

int main(void)
{
    g_fd_sortie = dup(STDOUT_FILENO);
    int fd = mkstemp(g_err);
    if (g_fd_sortie < 0 || fd < 0) {
        perror("initialisation");
        return 2;
    }
    fflush(stderr);
    dup2(fd, STDERR_FILENO);           /* copie stderr du journal -> fichier */
    close(fd);

    memset(&g_ctx, 0, sizeof g_ctx);
    g_ctx.fd = -1;
    g_ctx.adr.sin_family = AF_INET;
    g_ctx.adr.sin_port = htons(5555);
    inet_pton(AF_INET, "10.1.2.3", &g_ctx.adr.sin_addr);
    g_ctx.id_session = 42;

    afficher("Tests unitaires du protocole et de l'etat (hors reseau)\n");
    p00_last_vide();
    p01_alert_niveaux();
    p02_alert_invalides();
    p03_source_limites();
    p04_message();
    p05_stats();
    p06_quit();
    p07_last();
    p08_last_controle();
    p09_inconnues();
    p10_petit_tampon();
    p11_journal();
    p12_concurrence();

    char bilan[128];
    snprintf(bilan, sizeof bilan, "Bilan : %d tests  |  PASS %d  |  FAIL %d\n",
             g_pass + g_fail, g_pass, g_fail);
    afficher(bilan);
    unlink(g_err);
    close(g_fd_sortie);
    return g_fail == 0 ? 0 : 1;
}
