/*
 * journal.c — Journalisation thread-safe (EX-15).
 *
 * Format d'une ligne (sujet, EX-15) :
 *   2026-12-07T14:03:12 [WARN] s=12 127.0.0.1:51368 BUSY refuse
 *   2026-12-07T14:03:12 [INFO] s=- serveur START port=7000 ...
 * Horodatage local via localtime_r() (réentrante) ; « s=- serveur » désigne
 * un événement du serveur (ctx == NULL).
 *
 * Concurrence :
 *  - un mutex dédié (g_mutex) protège g_fichier, g_echecs_fichier et
 *    l'écriture elle-même ; aucun autre verrou n'est pris sous g_mutex et
 *    journaliser() ne rappelle jamais un autre module : g_mutex est donc
 *    toujours le DERNIER verrou de l'ordre global (EX-14) ;
 *  - toute la ligne est préparée HORS du mutex, dans des tampons locaux
 *    (pile du thread) ; la section critique se limite à écrire la ligne
 *    complète (un seul fputs par destination), d'où aucune ligne entrelacée.
 *
 * Neutralisation (anti-falsification) : tout octet de contrôle (dont \n et
 * \r), tout octet non ASCII et le caractère '\' sont remplacés par \xNN,
 * dans le message, le niveau et l'IP. Un client ne peut donc ni fabriquer
 * une fausse ligne, ni rendre ambiguë une séquence \xNN légitime.
 *
 * Politique en cas d'échec d'écriture :
 *  - l'échec n'interrompt jamais le serveur (pas d'exit, pas d'abort) ;
 *  - l'événement reste visible sur stderr même si le fichier échoue ;
 *  - un avertissement est émis sur stderr au premier échec fichier, puis
 *    seulement tous les 100 échecs, pour ne pas inonder la sortie ;
 *  - le nombre d'échecs est compté (g_echecs_fichier) et l'indicateur
 *    d'erreur du FILE est effacé, pour reprendre dès que le disque le permet.
 *
 * Messages trop longs : tronqués à TAILLE_MSG_BRUT - 1 octets, et la ligne
 * se termine alors par le marqueur « [tronque] » (jamais de troncature muette).
 *
 * Secrets : cette couche ne peut pas deviner ce qui est secret. Les
 * appelants ne doivent JAMAIS passer de mot de passe, clé ou jeton dans fmt.
 *
 * errno : journaliser() préserve errno, pour ne pas perturber l'appelant.
 */
#define _POSIX_C_SOURCE 200809L

#include "journal.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define TAILLE_MSG_BRUT 1024
#define TAILLE_MSG_SUR  (TAILLE_MSG_BRUT * 4 + 1) /* \xNN = 4 car. max/octet */
#define TAILLE_NIVEAU   16
#define TAILLE_CTX      128
#define TAILLE_TS       32
#define MARQUE_TRONQUE  " [tronque]"
#define PERMS_JOURNAL   0600     /* journal lisible par le seul propriétaire */

static FILE *g_fichier = NULL;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned long g_echecs_fichier = 0;

/*
 * Neutralise une chaîne : tout octet de contrôle (dont \n et \r), non ASCII
 * imprimable ou '\' est remplacé par \xNN. Un client ne peut donc jamais
 * fabriquer une fausse ligne de journal. dst est toujours terminé par '\0'
 * (taille >= 1 exigée). Retour : 1 si src a dû être tronquée, 0 sinon.
 */
static int neutraliser(char *dst, size_t taille, const char *src)
{
    static const char hex[] = "0123456789abcdef";
    size_t j = 0;

    for (size_t i = 0; src[i] != '\0'; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c >= 0x20 && c < 0x7f && c != '\\') {
            if (j + 1 >= taille) {          /* place pour 1 car. + '\0' */
                dst[j] = '\0';
                return 1;
            }
            dst[j++] = (char)c;
        } else {
            if (j + 4 >= taille) {          /* place pour \xNN + '\0'   */
                dst[j] = '\0';
                return 1;
            }
            dst[j++] = '\\';
            dst[j++] = 'x';
            dst[j++] = hex[c >> 4];
            dst[j++] = hex[c & 0x0f];
        }
    }
    dst[j] = '\0';
    return 0;
}

/* Horodatage local ISO 8601 (sans fuseau, format du sujet), via
 * localtime_r() : réentrante, contrairement à localtime() qui renvoie un
 * tampon statique partagé entre tous les threads. */
static void horodatage(char *buf, size_t taille)
{
    time_t maintenant = time(NULL);
    struct tm tm_local;

    if (maintenant == (time_t)-1 ||
        localtime_r(&maintenant, &tm_local) == NULL ||
        strftime(buf, taille, "%Y-%m-%dT%H:%M:%S", &tm_local) == 0) {
        snprintf(buf, taille, "0000-00-00T00:00:00");
    }
}

/* Décrit la session : « s=<id> <ip>:<port> », ou « s=- serveur » si ctx
 * est NULL. L'IP est convertie par inet_ntop() (réentrante, contrairement
 * à inet_ntoa()) depuis ctx->adr, le port par ntohs(). */
static void decrire_ctx(char *buf, size_t taille, const contexte_client_t *ctx)
{
    char ip[INET_ADDRSTRLEN];
    char ip_sur[INET_ADDRSTRLEN * 4];

    if (ctx == NULL) {
        snprintf(buf, taille, "s=- serveur");
        return;
    }
    if (inet_ntop(AF_INET, &ctx->adr.sin_addr, ip, sizeof ip) == NULL)
        snprintf(ip, sizeof ip, "?");
    neutraliser(ip_sur, sizeof ip_sur, ip);   /* défense en profondeur */

    int n = snprintf(buf, taille, "s=%lu %s:%u", ctx->id_session, ip_sur,
                     (unsigned)ntohs(ctx->adr.sin_port));
    if (n < 0)
        snprintf(buf, taille, "s=? ?");
    /* n >= taille est impossible : TAILLE_CTX couvre « s= » + 20 chiffres
     * + IP neutralisée + « :65535 ». snprintf a de toute façon borné buf. */
}

int journal_ouvrir(const char *chemin)
{
    if (chemin == NULL) {
        errno = EINVAL;
        return -1;
    }

    /* tzset() une fois, avant la création des threads : localtime_r()
     * n'est pas tenue par POSIX de lire le fuseau elle-même. */
    tzset();

    /* open() plutôt que fopen() : permissions 0600 dès la création,
     * O_NOFOLLOW (pas de lien symbolique piégé), O_CLOEXEC (descripteur
     * non hérité), O_APPEND (chaque écriture va en fin de fichier). */
    int fd = open(chemin, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW,
                  PERMS_JOURNAL);
    if (fd < 0)
        return -1;                          /* errno positionné par open */

    /* Fichier préexistant trop ouvert : on le restreint (fichiers
     * réguliers seulement, jamais un périphérique comme /dev/null). */
    struct stat st;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) &&
        (st.st_mode & 0777) != PERMS_JOURNAL) {
        if (fchmod(fd, PERMS_JOURNAL) < 0)
            fprintf(stderr, "[journal] chmod 0600 impossible errno=%d\n", errno);
    }

    FILE *f = fdopen(fd, "a");
    if (f == NULL) {
        int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    setvbuf(f, NULL, _IOLBF, 0); /* une ligne = un flush */

    pthread_mutex_lock(&g_mutex);
    FILE *ancien = g_fichier;               /* réouverture : pas de fuite */
    g_fichier = f;
    g_echecs_fichier = 0;
    pthread_mutex_unlock(&g_mutex);

    if (ancien != NULL && fclose(ancien) == EOF)
        fprintf(stderr, "[journal] fermeture ancien journal errno=%d\n", errno);
    return 0;
}

void journal_fermer(void)
{
    pthread_mutex_lock(&g_mutex);
    FILE *f = g_fichier;
    g_fichier = NULL;
    pthread_mutex_unlock(&g_mutex);

    /* fclose hors du mutex : plus aucun thread ne peut atteindre f. */
    if (f != NULL && fclose(f) == EOF)
        fprintf(stderr, "[journal] fermeture du journal errno=%d\n", errno);
}

void journaliser(const char *niveau, const contexte_client_t *ctx,
                 const char *fmt, ...)
{
    int errno_appelant = errno;
    char brut[TAILLE_MSG_BRUT];
    char sur[TAILLE_MSG_SUR];
    char niv[TAILLE_NIVEAU];
    char qui[TAILLE_CTX];
    char ts[TAILLE_TS];
    char ligne[TAILLE_TS + TAILLE_NIVEAU + TAILLE_CTX + TAILLE_MSG_SUR
               + sizeof MARQUE_TRONQUE + 8];
    int tronque = 0;

    /* Tout est préparé HORS du mutex : la section critique reste courte. */
    if (fmt == NULL) {
        snprintf(brut, sizeof brut, "(format absent)");
    } else {
        va_list ap;
        va_start(ap, fmt);
        int n = vsnprintf(brut, sizeof brut, fmt, ap);
        va_end(ap);
        if (n < 0)
            snprintf(brut, sizeof brut, "(erreur de formatage)");
        else if ((size_t)n >= sizeof brut)
            tronque = 1;                    /* brut est terminé par '\0' */
    }

    if (neutraliser(sur, sizeof sur, brut))
        tronque = 1;
    neutraliser(niv, sizeof niv, niveau != NULL ? niveau : "?");
    decrire_ctx(qui, sizeof qui, ctx);
    horodatage(ts, sizeof ts);

    int n = snprintf(ligne, sizeof ligne, "%s [%s] %s %s%s\n", ts, niv, qui,
                     sur, tronque ? MARQUE_TRONQUE : "");
    if (n < 0) {
        snprintf(ligne, sizeof ligne, "%s [%s] %s (ligne illisible)\n",
                 ts, niv, qui);
    } else if ((size_t)n >= sizeof ligne) {
        /* Impossible par construction (somme des tailles) ; si cela arrivait,
         * la ligne resterait une seule ligne, terminée par '\n'. */
        ligne[sizeof ligne - 2] = '\n';
    }

    pthread_mutex_lock(&g_mutex);

    if (g_fichier != NULL) {
        if (fputs(ligne, g_fichier) == EOF || fflush(g_fichier) == EOF) {
            int e = errno;
            clearerr(g_fichier);            /* reprise possible ensuite */
            g_echecs_fichier++;
            if (g_echecs_fichier == 1 || g_echecs_fichier % 100 == 0) {
                /* errno en nombre : strerror() n'est pas réentrante. */
                fprintf(stderr,
                        "%s [ERROR] s=- serveur journal : ecriture fichier "
                        "impossible errno=%d (%lu echec(s))\n",
                        ts, e, g_echecs_fichier);
            }
        }
    }
    fputs(ligne, stderr); /* toujours, même si le fichier échoue */

    pthread_mutex_unlock(&g_mutex);
    errno = errno_appelant;
}
