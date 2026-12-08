/*
 * journal.c — Journalisation thread-safe et neutralisée (EX-15).
 *
 * Responsable : Joseph.
 *
 * Seul verrou utilisé ici : verrou_journal. Le formatage et la
 * neutralisation se font AVANT de prendre le verrou (travail local au
 * thread) ; la section critique ne contient que les écritures, pour que
 * deux lignes ne s'entrelacent jamais.
 */
#include "journal.h"

#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define TAILLE_MESSAGE   1024                 /* message brut formaté      */
#define TAILLE_PROPRE    (TAILLE_MESSAGE * 4) /* pire cas : tout en \xNN    */

static pthread_mutex_t verrou_journal = PTHREAD_MUTEX_INITIALIZER;
static FILE *fichier_journal = NULL;          /* protégé par verrou_journal */
static unsigned long nb_echecs = 0;           /* protégé par verrou_journal */

int journal_ouvrir(const char *chemin)
{
    FILE *f = fopen(chemin, "a");
    if (f == NULL)
        return -1;

    pthread_mutex_lock(&verrou_journal);
    fichier_journal = f;
    pthread_mutex_unlock(&verrou_journal);
    return 0;
}

void journal_fermer(void)
{
    pthread_mutex_lock(&verrou_journal);
    if (fichier_journal != NULL) {
        if (fclose(fichier_journal) != 0)
            perror("fclose(journal)");
        fichier_journal = NULL;
    }
    pthread_mutex_unlock(&verrou_journal);
}

unsigned long journal_nb_echecs(void)
{
    pthread_mutex_lock(&verrou_journal);
    unsigned long n = nb_echecs;
    pthread_mutex_unlock(&verrou_journal);
    return n;
}

size_t journal_neutraliser(char *dst, size_t taille, const char *src)
{
    static const char hexa[] = "0123456789abcdef";
    size_t j = 0;

    if (taille == 0)
        return 0;

    for (size_t i = 0; src[i] != '\0'; i++) {
        unsigned char c = (unsigned char)src[i];
        /* Imprimable ASCII, sauf '\' (échappé pour rester non ambigu). */
        if (c >= 0x20 && c < 0x7F && c != '\\') {
            if (j + 1 >= taille)
                break;
            dst[j++] = (char)c;
        } else {
            if (j + 4 >= taille)
                break;
            dst[j++] = '\\';
            dst[j++] = 'x';
            dst[j++] = hexa[c >> 4];
            dst[j++] = hexa[c & 0x0F];
        }
    }
    dst[j] = '\0';
    return j;
}

void journaliser(const char *niveau, const contexte_client_t *ctx,
                 const char *fmt, ...)
{
    /* 1) Horodatage local, réentrant. */
    char date[32] = "date-inconnue";
    time_t maintenant = time(NULL);
    struct tm tm_local;
    if (maintenant != (time_t)-1 && localtime_r(&maintenant, &tm_local) != NULL)
        strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%S", &tm_local);

    /* 2) Identité de la session : s=<id> <ip>:<port>, ou "s=- -". */
    char qui[64] = "s=- -";
    if (ctx != NULL) {
        char ip[INET_ADDRSTRLEN] = "?";
        if (inet_ntop(AF_INET, &ctx->adr.sin_addr, ip, sizeof ip) == NULL)
            strcpy(ip, "?");    /* "?" tient toujours dans ip */
        snprintf(qui, sizeof qui, "s=%lu %s:%u", ctx->id_session, ip,
                 (unsigned)ntohs(ctx->adr.sin_port));
    }

    /* 3) Message formaté (borné), puis neutralisé. */
    char brut[TAILLE_MESSAGE];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(brut, sizeof brut, fmt, ap);
    va_end(ap);
    if (n < 0)
        snprintf(brut, sizeof brut, "(erreur de formatage du journal)");

    char propre[TAILLE_PROPRE];
    journal_neutraliser(propre, sizeof propre, brut);
    const char *suffixe = ((size_t)n >= sizeof brut) ? " [tronque]" : "";

    /* 4) Section critique minimale : uniquement les écritures. */
    pthread_mutex_lock(&verrou_journal);
    int echec_fichier = 0, err = 0;
    if (fichier_journal != NULL) {
        if (fprintf(fichier_journal, "%s [%s] %s %s%s\n",
                    date, niveau, qui, propre, suffixe) < 0
            || fflush(fichier_journal) != 0) {
            err = errno;                /* sauvé avant tout autre appel */
            echec_fichier = 1;
            nb_echecs++;
        }
    }
    fprintf(stderr, "%s [%s] %s %s%s\n", date, niveau, qui, propre, suffixe);
    /* Signalé une seule fois pour ne pas inonder stderr. strerror() n'est
     * pas garantie réentrante : on affiche le numéro errno. */
    if (echec_fichier && nb_echecs == 1)
        fprintf(stderr, "journal: echec d'ecriture du fichier journal "
                        "(errno=%d) : copie sur stderr uniquement\n", err);
    pthread_mutex_unlock(&verrou_journal);
}
