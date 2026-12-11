/*
 * tests/test_journal.c — Tests unitaires du journal (EX-15), hors réseau.
 *
 * Lancé par `make test-journal` (binaire normal, puis sous Valgrind),
 * `make test-journal-tsan` et `make test-journal-asan`.
 *
 * Chaque test écrit dans un fichier temporaire, relit le fichier et vérifie
 * le format exact des lignes. stderr est redirigé vers un fichier pendant
 * les tests (dup2), pour vérifier aussi la copie sur stderr.
 *
 * Sortie : une ligne PASS/FAIL par test, puis un bilan ; code 0 si 0 FAIL.
 */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "journal.h"

#define NB_THREADS       8
#define LIGNES_PAR_THREAD 2000
#define TAILLE_LECTURE   (8 * 1024 * 1024)

/* Format d'une ligne : horodatage local, niveau, session, message. */
static const char *MOTIF_LIGNE =
    "^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2} "
    "\\[[!-~]+\\] s=([0-9]+ [0-9.]+:[0-9]+|- serveur) [ -~]*$";

static char g_dossier[] = "/tmp/test_journal.XXXXXX";
static char g_chemin[256];        /* journal du test courant              */
static char g_err[256];           /* copie de stderr du test courant      */
static int  g_fd_stderr = -1;     /* stderr d'origine, pour les résultats */
static int  g_pass = 0, g_fail = 0;
static regex_t g_regex;

/* ------------------------------------------------------------ utilitaires */
static void sortie(const char *fmt, const char *a, const char *b)
{
    char buf[1024];
    int n = snprintf(buf, sizeof buf, fmt, a, b);
    if (n <= 0)
        return;
    size_t reste = (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1;
    const char *p = buf;
    while (reste > 0) {                 /* écriture complète, reprise EINTR */
        ssize_t w = write(g_fd_stderr, p, reste);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return;
        p += w;
        reste -= (size_t)w;
    }
}

static void resultat(const char *id, const char *titre, int ok, const char *detail)
{
    char t[256];
    snprintf(t, sizeof t, "[%s] %s", id, titre);
    sortie("%-62s %s\n", t, ok ? "PASS" : "FAIL");
    if (!ok && detail != NULL && detail[0] != '\0')
        sortie("      -> %s%s\n", detail, "");
    if (ok)
        g_pass++;
    else
        g_fail++;
}

/* Prépare un journal neuf et redirige stderr vers un fichier neuf. */
static int preparer(const char *nom)
{
    snprintf(g_chemin, sizeof g_chemin, "%s/%s.log", g_dossier, nom);
    snprintf(g_err, sizeof g_err, "%s/%s.err", g_dossier, nom);
    unlink(g_chemin);
    fflush(stderr);
    int fd = open(g_err, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0)
        return -1;
    dup2(fd, STDERR_FILENO);
    close(fd);
    return journal_ouvrir(g_chemin);
}

static void terminer(void)
{
    journal_fermer();
    fflush(stderr);
}

/* Lit un fichier entier (alloué, terminé par '\0'). NULL si erreur. */
static char *lire_fichier(const char *chemin, size_t *taille)
{
    FILE *f = fopen(chemin, "r");
    if (f == NULL)
        return NULL;
    char *buf = malloc(TAILLE_LECTURE + 1);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, TAILLE_LECTURE, f);
    fclose(f);
    buf[n] = '\0';
    if (taille != NULL)
        *taille = n;
    return buf;
}

static size_t compter_lignes(const char *buf)
{
    size_t n = 0;
    for (const char *p = buf; *p != '\0'; p++)
        if (*p == '\n')
            n++;
    return n;
}

/* Vérifie que chaque ligne de buf respecte le format et que buf se termine
 * par '\n'. Retour : nombre de lignes conformes, ou -1 au premier écart. */
static long verifier_lignes(char *buf, char *detail, size_t td)
{
    long n = 0;
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] != '\n') {
        snprintf(detail, td, "derniere ligne sans \\n");
        return -1;
    }
    char *sauve = NULL;
    for (char *l = strtok_r(buf, "\n", &sauve); l != NULL;
         l = strtok_r(NULL, "\n", &sauve)) {
        if (regexec(&g_regex, l, 0, NULL, 0) != 0) {
            snprintf(detail, td, "ligne non conforme : %.150s", l);
            return -1;
        }
        n++;
    }
    return n;
}

/* Extrait la partie après l'en-tête « ts [NIV] s=... » : le message. */
static const char *message_de(const char *ligne, const char *apres)
{
    const char *p = strstr(ligne, apres);
    return p != NULL ? p + strlen(apres) : NULL;
}

static contexte_client_t ctx_test(const char *ip, unsigned port, unsigned long id)
{
    contexte_client_t c;
    memset(&c, 0, sizeof c);
    c.fd = -1;
    c.adr.sin_family = AF_INET;
    c.adr.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, ip, &c.adr.sin_addr);
    c.id_session = id;
    return c;
}

/* ------------------------------------------------------------------ tests */
static void j01_simple(void)
{
    char d[512] = "";
    int ok = preparer("j01") == 0;
    journaliser("INFO", NULL, "START port=%d", 7000);
    terminer();
    char *buf = lire_fichier(g_chemin, NULL);
    ok = ok && buf != NULL && compter_lignes(buf) == 1;
    const char *m = buf != NULL ? message_de(buf, " [INFO] s=- serveur ") : NULL;
    ok = ok && m != NULL && strcmp(m, "START port=7000\n") == 0;
    if (ok) {
        char copie[512];
        snprintf(copie, sizeof copie, "%s", buf);
        ok = verifier_lignes(copie, d, sizeof d) == 1;
    } else {
        snprintf(d, sizeof d, "obtenu : %.200s", buf != NULL ? buf : "(rien)");
    }
    resultat("J01", "Journalisation simple (format, horodatage)", ok, d);
    free(buf);
}

static void j02_contexte(void)
{
    char d[512] = "";
    contexte_client_t c = ctx_test("127.0.0.1", 51368, 12);
    int ok = preparer("j02") == 0;
    journaliser("WARN", &c, "BUSY refuse");
    c = ctx_test("192.168.100.254", 65535, 18446744073709551615UL);
    journaliser("CRIT", &c, "id=%d", 3);
    terminer();
    char *buf = lire_fichier(g_chemin, NULL);
    ok = ok && buf != NULL && compter_lignes(buf) == 2
         && strstr(buf, " [WARN] s=12 127.0.0.1:51368 BUSY refuse\n") != NULL
         && strstr(buf, " [CRIT] s=18446744073709551615 192.168.100.254:65535 id=3\n") != NULL;
    if (!ok)
        snprintf(d, sizeof d, "obtenu : %.300s", buf != NULL ? buf : "(rien)");
    resultat("J02", "Avec contexte client (inet_ntop, ntohs, %lu)", ok, d);
    free(buf);
}

static void j03_sans_contexte(void)
{
    char d[512] = "";
    int ok = preparer("j03") == 0;
    journaliser("INFO", NULL, "SHUTDOWN");
    journaliser(NULL, NULL, "niveau absent");
    terminer();
    char *buf = lire_fichier(g_chemin, NULL);
    ok = ok && buf != NULL && compter_lignes(buf) == 2
         && strstr(buf, " [INFO] s=- serveur SHUTDOWN\n") != NULL
         && strstr(buf, " [?] s=- serveur niveau absent\n") != NULL;
    if (!ok)
        snprintf(d, sizeof d, "obtenu : %.300s", buf != NULL ? buf : "(rien)");
    resultat("J03", "Sans contexte client (ctx NULL, niveau NULL)", ok, d);
    free(buf);
}

static void j04_neutralisation(void)
{
    char d[512] = "";
    contexte_client_t c = ctx_test("10.0.0.1", 4000, 7);
    int ok = preparer("j04") == 0;
    /* Tentative de fausse ligne : \n puis une ligne de journal plausible. */
    journaliser("INFO", &c, "ALERT %s",
                "x\n2026-01-01T00:00:00 [CRIT] s=- serveur FAUX\rfin");
    journaliser("INFO", &c, "ctl %s", "\x01\x1b[31m\x7f\\x41\xc3\xa9\t");
    journaliser("IN\nFO", &c, "niveau piege");
    terminer();
    char *buf = lire_fichier(g_chemin, NULL);
    ok = ok && buf != NULL && compter_lignes(buf) == 3
         && strstr(buf, "ALERT x\\x0a2026-01-01T00:00:00 [CRIT] s=- serveur FAUX\\x0dfin\n") != NULL
         && strstr(buf, "ctl \\x01\\x1b[31m\\x7f\\x5cx41\\xc3\\xa9\\x09\n") != NULL
         && strstr(buf, " [IN\\x0aFO] s=7 10.0.0.1:4000 niveau piege\n") != NULL;
    if (ok) {
        char copie[2048];
        snprintf(copie, sizeof copie, "%s", buf);
        ok = verifier_lignes(copie, d, sizeof d) == 3;
    } else {
        snprintf(d, sizeof d, "obtenu : %.400s", buf != NULL ? buf : "(rien)");
    }
    resultat("J04", "Neutralisation des caracteres de controle", ok, d);
    free(buf);
}

static void j05_grands_messages(void)
{
    char d[512] = "";
    static char grand[5000], exact[1024], ctl[1024];
    memset(grand, 'A', sizeof grand - 1);
    grand[sizeof grand - 1] = '\0';
    memset(exact, 'B', sizeof exact - 1);       /* 1023 octets : tient pile */
    exact[sizeof exact - 1] = '\0';
    memset(ctl, '\x01', sizeof ctl - 1);        /* 1023 x \x01 -> 4092 car. */
    ctl[sizeof ctl - 1] = '\0';

    int ok = preparer("j05") == 0;
    journaliser("INFO", NULL, "%s", grand);
    journaliser("INFO", NULL, "%s", exact);
    journaliser("INFO", NULL, "%s", ctl);
    journaliser("INFO", NULL, "%s%s", exact, "C");   /* 1024 : tronqué */
    terminer();

    char *buf = lire_fichier(g_chemin, NULL);
    ok = ok && buf != NULL && compter_lignes(buf) == 4;
    char *sauve = NULL, *l[4] = { NULL };
    if (ok) {
        l[0] = strtok_r(buf, "\n", &sauve);
        for (int i = 1; i < 4; i++)
            l[i] = strtok_r(NULL, "\n", &sauve);
        const char *m0 = message_de(l[0], "s=- serveur ");
        const char *m1 = message_de(l[1], "s=- serveur ");
        const char *m2 = message_de(l[2], "s=- serveur ");
        const char *m3 = message_de(l[3], "s=- serveur ");
        ok = m0 && m1 && m2 && m3
             && strlen(m0) == 1023 + strlen(" [tronque]")
             && strcmp(m0 + 1023, " [tronque]") == 0
             && strlen(m1) == 1023 && strstr(m1, "[tronque]") == NULL
             && strlen(m2) == 1023 * 4 && strstr(m2, "[tronque]") == NULL
             && strlen(m3) == 1023 + strlen(" [tronque]");
        if (!ok)
            snprintf(d, sizeof d, "longueurs : %zu %zu %zu %zu",
                     m0 ? strlen(m0) : 0, m1 ? strlen(m1) : 0,
                     m2 ? strlen(m2) : 0, m3 ? strlen(m3) : 0);
    }
    resultat("J05", "Messages de grande taille (bornes, marqueur [tronque])", ok, d);
    free(buf);
}

static void j06_echec_ecriture(void)
{
    char d[512] = "";
    /* /dev/full : toute écriture échoue avec ENOSPC (28). */
    int ok = preparer("j06") == 0;             /* redirige stderr        */
    journal_fermer();
    ok = ok && journal_ouvrir("/dev/full") == 0;
    for (int i = 0; i < 150; i++)
        journaliser("INFO", NULL, "evenement %d", i);
    terminer();
    char *err = lire_fichier(g_err, NULL);
    size_t avert = 0, copies = 0;
    if (err != NULL) {
        for (const char *p = err; (p = strstr(p, "ecriture fichier impossible errno=28")) != NULL; p++)
            avert++;
        for (const char *p = err; (p = strstr(p, "[INFO] s=- serveur evenement ")) != NULL; p++)
            copies++;
    }
    ok = ok && err != NULL && avert == 2 && copies == 150
         && strstr(err, "errno=28 (1 echec(s))") != NULL
         && strstr(err, "errno=28 (100 echec(s))") != NULL;
    if (!ok)
        snprintf(d, sizeof d, "avertissements=%zu (attendu 2), copies stderr=%zu (attendu 150)",
                 avert, copies);
    resultat("J06", "Erreurs d'ecriture (/dev/full) : stderr, 1 avert./100", ok, d);
    free(err);
}

static void j07_ouverture(void)
{
    char d[512] = "";
    struct stat st;
    char lien[300], cible[300];
    int ok = 1;

    errno = 0;
    ok = ok && journal_ouvrir(NULL) == -1 && errno == EINVAL;
    errno = 0;
    ok = ok && journal_ouvrir("/repertoire/inexistant/soc.log") == -1 && errno == ENOENT;
    if (!ok)
        snprintf(d, sizeof d, "chemin NULL ou repertoire absent accepte");

    /* Création : 0600, même avec un umask permissif. */
    mode_t ancien = umask(0);
    ok = ok && preparer("j07") == 0;
    umask(ancien);
    ok = ok && stat(g_chemin, &st) == 0 && (st.st_mode & 0777) == 0600;
    terminer();
    if (!ok && d[0] == '\0')
        snprintf(d, sizeof d, "permissions a la creation : %o", (unsigned)(st.st_mode & 0777));

    /* Fichier préexistant 0644 : ramené à 0600. */
    chmod(g_chemin, 0644);
    ok = ok && journal_ouvrir(g_chemin) == 0;
    ok = ok && stat(g_chemin, &st) == 0 && (st.st_mode & 0777) == 0600;
    /* Réouverture sans fermeture : l'ancien FILE est fermé (Valgrind). */
    ok = ok && journal_ouvrir(g_chemin) == 0;
    journal_fermer();
    journal_fermer();                           /* double fermeture sûre */
    if (!ok && d[0] == '\0')
        snprintf(d, sizeof d, "fichier existant non restreint : %o", (unsigned)(st.st_mode & 0777));

    /* Lien symbolique refusé (O_NOFOLLOW). */
    snprintf(cible, sizeof cible, "%s/cible", g_dossier);
    snprintf(lien, sizeof lien, "%s/lien.log", g_dossier);
    int fd = open(cible, O_WRONLY | O_CREAT, 0600);
    if (fd >= 0)
        close(fd);
    ok = ok && symlink(cible, lien) == 0;
    errno = 0;
    ok = ok && journal_ouvrir(lien) == -1 && errno == ELOOP;
    if (!ok && d[0] == '\0')
        snprintf(d, sizeof d, "lien symbolique accepte");
    unlink(lien);
    unlink(cible);
    resultat("J07", "Ouverture : erreurs, permissions 0600, O_NOFOLLOW", ok, d);
}

static void j08_errno_et_sans_fichier(void)
{
    char d[512] = "";
    int ok = preparer("j08") == 0;
    journal_fermer();                           /* plus de fichier */
    errno = EPIPE;
    journaliser("WARN", NULL, "sans fichier");
    ok = ok && errno == EPIPE;
    fflush(stderr);
    char *err = lire_fichier(g_err, NULL);
    ok = ok && err != NULL && strstr(err, " [WARN] s=- serveur sans fichier\n") != NULL;
    if (!ok)
        snprintf(d, sizeof d, "errno modifie ou ligne absente de stderr");
    resultat("J08", "errno preserve ; stderr seul si journal ferme", ok, d);
    free(err);
}

/* ------------------------------------------------------------ concurrence */
static void *ecrivain(void *arg)
{
    unsigned long t = (unsigned long)(size_t)arg;
    contexte_client_t c = ctx_test("127.0.0.1", 40000 + (unsigned)t, t);
    for (int i = 0; i < LIGNES_PAR_THREAD; i++)
        journaliser("INFO", &c, "t=%lu i=%d donnees=%s", t, i,
                    "abcdefghijklmnopqrstuvwxyz0123456789");
    return NULL;
}

/* Chaque ligne doit être entière ; pour chaque thread, i = 0, 1, 2... */
static int verifier_concurrence(char *buf, char *d, size_t td)
{
    int suivant[NB_THREADS] = { 0 };
    char copie_d[256];
    char *copie = strdup(buf);
    if (copie == NULL)
        return 0;
    long n = verifier_lignes(copie, copie_d, sizeof copie_d);
    free(copie);
    if (n != (long)NB_THREADS * LIGNES_PAR_THREAD) {
        snprintf(d, td, "%ld lignes conformes sur %d (%s)", n,
                 NB_THREADS * LIGNES_PAR_THREAD, copie_d);
        return 0;
    }
    char *sauve = NULL;
    for (char *l = strtok_r(buf, "\n", &sauve); l != NULL;
         l = strtok_r(NULL, "\n", &sauve)) {
        unsigned long s, t;
        unsigned port;
        int i;
        const char *p = strstr(l, "] s=");
        if (p == NULL || sscanf(p, "] s=%lu 127.0.0.1:%u t=%lu i=%d donnees=", &s, &port, &t, &i) != 4
            || s != t || port != 40000 + t || t >= NB_THREADS || i != suivant[t]) {
            snprintf(d, td, "ligne melangee ou desordonnee : %.150s", l);
            return 0;
        }
        if (strcmp(strstr(l, "donnees=") + 8, "abcdefghijklmnopqrstuvwxyz0123456789") != 0) {
            snprintf(d, td, "ligne tronquee : %.150s", l);
            return 0;
        }
        suivant[t]++;
    }
    return 1;
}

static void j09_concurrence(void)
{
    char d[512] = "";
    pthread_t th[NB_THREADS];
    int ok = preparer("j09") == 0;
    int crees = 0;
    for (size_t t = 0; t < NB_THREADS; t++)
        if (pthread_create(&th[t], NULL, ecrivain, (void *)t) == 0)
            crees++;
    for (int t = 0; t < crees; t++)
        pthread_join(th[t], NULL);
    terminer();
    ok = ok && crees == NB_THREADS;

    char *buf = lire_fichier(g_chemin, NULL);
    char *err = lire_fichier(g_err, NULL);
    ok = ok && buf != NULL && err != NULL;
    if (ok && !verifier_concurrence(buf, d, sizeof d)) {
        ok = 0;
        strncat(d, " [fichier]", sizeof d - strlen(d) - 1);
    }
    if (ok && !verifier_concurrence(err, d, sizeof d)) {
        ok = 0;
        strncat(d, " [stderr]", sizeof d - strlen(d) - 1);
    }
    char titre[128];
    snprintf(titre, sizeof titre, "%d threads x %d lignes : integrite fichier + stderr",
             NB_THREADS, LIGNES_PAR_THREAD);
    resultat("J09", titre, ok, d);
    free(buf);
    free(err);
}

/* Échecs d'écriture simultanés : le compteur d'échecs est partagé. Sous
 * mutex, il compte exactement NB_THREADS x LIGNES_PAR_THREAD échecs, donc
 * 1 + (total / 100) avertissements ; sans mutex, TSan signale la course. */
static void j10_echecs_concurrents(void)
{
    char d[512] = "";
    pthread_t th[NB_THREADS];
    int ok = preparer("j10") == 0;
    journal_fermer();
    ok = ok && journal_ouvrir("/dev/full") == 0;
    int crees = 0;
    for (size_t t = 0; t < NB_THREADS; t++)
        if (pthread_create(&th[t], NULL, ecrivain, (void *)t) == 0)
            crees++;
    for (int t = 0; t < crees; t++)
        pthread_join(th[t], NULL);
    terminer();
    ok = ok && crees == NB_THREADS;

    char *err = lire_fichier(g_err, NULL);
    size_t avert = 0;
    const size_t total = (size_t)NB_THREADS * LIGNES_PAR_THREAD;
    if (err != NULL)
        for (const char *p = err; (p = strstr(p, "ecriture fichier impossible")) != NULL; p++)
            avert++;
    char dernier[64];
    snprintf(dernier, sizeof dernier, "(%zu echec(s))", total);
    ok = ok && err != NULL && avert == 1 + total / 100 && strstr(err, dernier) != NULL;
    if (!ok)
        snprintf(d, sizeof d, "avertissements=%zu (attendu %zu)", avert, 1 + total / 100);
    resultat("J10", "Echecs d'ecriture simultanes : compteur exact", ok, d);
    free(err);
}

int main(void)
{
    g_fd_stderr = dup(STDERR_FILENO);
    if (g_fd_stderr < 0 || mkdtemp(g_dossier) == NULL) {
        perror("initialisation");
        return 2;
    }
    if (regcomp(&g_regex, MOTIF_LIGNE, REG_EXTENDED | REG_NOSUB) != 0) {
        fprintf(stderr, "regcomp\n");
        return 2;
    }

    sortie("Tests unitaires du journal (EX-15)%s%s\n", "", "");
    j01_simple();
    j02_contexte();
    j03_sans_contexte();
    j04_neutralisation();
    j05_grands_messages();
    j06_echec_ecriture();
    j07_ouverture();
    j08_errno_et_sans_fichier();
    j09_concurrence();
    j10_echecs_concurrents();

    char bilan[128];
    snprintf(bilan, sizeof bilan, "Bilan : %d tests  |  PASS %d  |  FAIL %d\n",
             g_pass + g_fail, g_pass, g_fail);
    sortie("%s%s", bilan, "");

    /* Nettoyage du dossier temporaire. */
    const char *noms[] = { "j01", "j02", "j03", "j04", "j05", "j06", "j07", "j08", "j09", "j10" };
    char p[300];
    for (size_t i = 0; i < sizeof noms / sizeof noms[0]; i++) {
        snprintf(p, sizeof p, "%s/%s.log", g_dossier, noms[i]);
        unlink(p);
        snprintf(p, sizeof p, "%s/%s.err", g_dossier, noms[i]);
        unlink(p);
    }
    rmdir(g_dossier);
    regfree(&g_regex);
    dup2(g_fd_stderr, STDERR_FILENO);
    close(g_fd_stderr);
    return g_fail == 0 ? 0 : 1;
}
