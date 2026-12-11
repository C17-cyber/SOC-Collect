/*
 * journal.c — Journalisation thread-safe (EX-15).
 *
 * Politique en cas d'échec d'écriture :
 *  - l'échec n'interrompt jamais le serveur (pas d'exit, pas d'abort) ;
 *  - l'événement reste visible sur stderr même si le fichier échoue ;
 *  - un avertissement est émis sur stderr au premier échec fichier, puis
 *    seulement tous les 100 échecs, pour ne pas inonder la sortie ;
 *  - le nombre d'échecs est compté (g_echecs_fichier).
 *
 * Secrets : cette couche ne peut pas deviner ce qui est secret. Les
 * appelants ne doivent JAMAIS passer de mot de passe, clé ou jeton dans fmt.
 */
#define _POSIX_C_SOURCE 200809L

#include "journal.h"

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define TAILLE_MSG_BRUT 1024
#define TAILLE_MSG_SUR  (TAILLE_MSG_BRUT * 4 + 1) /* \xNN = 4 car. max/octet */
#define TAILLE_CTX      128

static FILE *g_fichier = NULL;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned long g_echecs_fichier = 0;

/*
 * Neutralise une chaîne : tout octet de contrôle (dont \n et \r) ou non
 * ASCII imprimable est remplacé par \xNN. Un client ne peut donc jamais
 * fabriquer une fausse ligne de journal. Retourne dst.
 */
static char *neutraliser(char *dst, size_t taille, const char *src)
{
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0'; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c >= 0x20 && c < 0x7f && c != '\\') {
            if (j + 1 >= taille)
                break;
            dst[j++] = (char)c;
        } else {
            if (j + 4 >= taille)
                break;
            j += (size_t)snprintf(dst + j, taille - j, "\\x%02x", c);
        }
    }
    dst[j] = '\0';
    return dst;
}

/* Horodatage ISO 8601 en UTC, via gmtime_r (réentrante). */
static void horodatage(char *buf, size_t taille)
{
    time_t maintenant = time(NULL);
    struct tm tm_utc;

    if (gmtime_r(&maintenant, &tm_utc) == NULL ||
        strftime(buf, taille, "%Y-%m-%dT%H:%M:%SZ", &tm_utc) == 0) {
        snprintf(buf, taille, "?");
    }
}

/*
 * Décrit la session. ADAPTER aux vrais champs de contexte_client_t
 * (voir commun.h). Les champs ci-dessous sont des hypothèses.
 */
static void decrire_ctx(char *buf, size_t taille, const contexte_client_t *ctx)
{
    if (ctx == NULL) {
        snprintf(buf, taille, "serveur");
        return;
    }
    char ip[TAILLE_CTX];
    neutraliser(ip, sizeof ip, ctx->ip);            /* HYPOTHÈSE : char ip[] */
    snprintf(buf, taille, "%s:%d#%d", ip, (int)ctx->port,
             (int)ctx->id_session);                 /* HYPOTHÈSE : port, id_session */
}

int journal_ouvrir(const char *chemin)
{
    FILE *f = fopen(chemin, "a");
    if (f == NULL)
        return -1; /* errno positionné par fopen */

    setvbuf(f, NULL, _IOLBF, 0); /* une ligne = un flush */

    pthread_mutex_lock(&g_mutex);
    g_fichier = f;
    g_echecs_fichier = 0;
    pthread_mutex_unlock(&g_mutex);
    return 0;
}

void journal_fermer(void)
{
    pthread_mutex_lock(&g_mutex);
    if (g_fichier != NULL) {
        fclose(g_fichier);
        g_fichier = NULL;
    }
    pthread_mutex_unlock(&g_mutex);
}

void journaliser(const char *niveau, const contexte_client_t *ctx,
                 const char *fmt, ...)
{
    char brut[TAILLE_MSG_BRUT];
    char sur[TAILLE_MSG_SUR];
    char niv[16];
    char qui[TAILLE_CTX * 2];
    char ts[32];
    char ligne[TAILLE_MSG_SUR + 256];

    /* Tout est préparé HORS du mutex : la section critique reste courte. */
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(brut, sizeof brut, fmt, ap); /* tronque si trop long */
    va_end(ap);

    neutraliser(sur, sizeof sur, brut);
    neutraliser(niv, sizeof niv, niveau != NULL ? niveau : "?");
    decrire_ctx(qui, sizeof qui, ctx);
    horodatage(ts, sizeof ts);

    snprintf(ligne, sizeof ligne, "%s [%s] [%s] %s\n", ts, niv, qui, sur);

    pthread_mutex_lock(&g_mutex);

    if (g_fichier != NULL) {
        if (fputs(ligne, g_fichier) == EOF || fflush(g_fichier) == EOF) {
            g_echecs_fichier++;
            if (g_echecs_fichier == 1 || g_echecs_fichier % 100 == 0) {
                fprintf(stderr,
                        "%s [ERROR] [journal] ecriture fichier impossible "
                        "(%lu echec(s)) : %s\n",
                        ts, g_echecs_fichier, strerror(errno));
            }
        }
    }
    fputs(ligne, stderr); /* toujours, même si le fichier échoue */

    pthread_mutex_unlock(&g_mutex);
}