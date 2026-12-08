/*
 * stubs/journal_stub.c — TEMPORAIRE. N'implémente PAS EX-15.
 *
 * Permet de compiler et de tester le socle réseau tant que journal.c
 * (Joseph) n'existe pas. Le Makefile l'abandonne automatiquement dès qu'un
 * fichier journal.c est présent à la racine.
 *
 * Limites volontaires : aucun fichier soc.log, pas d'horodatage, pas de
 * mutex dédié, aucune neutralisation du contenu. Chaque événement est écrit
 * sur stderr, préfixé par [STUB], pour pouvoir observer le serveur.
 */
#include <stdarg.h>
#include <stdio.h>

#include "journal.h"

int journal_ouvrir(const char *chemin)
{
    (void)chemin;
    return 0;
}

void journal_fermer(void)
{
}

void journaliser(const char *niveau, const contexte_client_t *ctx,
                 const char *fmt, ...)
{
    char msg[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    if (ctx != NULL)
        fprintf(stderr, "[STUB] [%s] s=%lu %s\n", niveau, ctx->id_session, msg);
    else
        fprintf(stderr, "[STUB] [%s] s=- %s\n", niveau, msg);
}
