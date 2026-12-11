/*
 * protocole.c — Commandes métier du thème A (SOC-Collect), EX-11.
 *
 * Contrat (protocole.h, imposé par le sujet) : traiter_commande() reçoit une
 * ligne complète, sans '\n' ni '\r' final ni octet nul (garanti par le
 * socle), et écrit UNE réponse terminée par '\n' dans reponse.
 *
 * Grammaire (un seul espace entre les mots, mots-clés en majuscules) :
 *   ALERT <INFO|WARN|CRIT> <source> <message>   -> OK <id>
 *   STATS                                       -> STATS total=<n> info=<n>
 *                                                  warn=<n> crit=<n> actifs=<n>
 *   LAST <k>          (bonus, 1 <= k <= 10)     -> k lignes « <id> <niveau>
 *                                                  <source> <message> », END
 *   QUIT                                        -> BYE, puis fermeture
 * Erreurs (session maintenue) :
 *   ERR 400 UNKNOWN_CMD    mot-clé inconnu (casse comprise) ou ligne vide
 *   ERR 400 MISSING_ARG    argument absent ou vide (espace doublé, fin vide)
 *   ERR 400 TOO_MANY_ARGS  argument en trop (STATS, QUIT, LAST)
 *   ERR 400 BAD_LEVEL      niveau autre que INFO, WARN, CRIT
 *   ERR 400 BAD_SOURCE     source hors [A-Za-z0-9_-]{1,32}
 *   ERR 400 BAD_ARG        k non numérique, négatif ou hors de 1..10
 *
 * Analyse sans strtok (non réentrant : état caché partagé entre threads) ni
 * atoi (aucune détection d'erreur) : on découpe avec strcspn() sur la ligne
 * en lecture seule et on convertit k avec strtol() entièrement contrôlé.
 *
 * Concurrence : protocole.c n'a AUCUNE variable partagée. L'état est dans
 * etat.c ; journaliser() et serveur_clients_actifs() sont appelées hors de
 * verrou_etat (ordre des verrous : etat.h).
 */
#define _POSIX_C_SOURCE 200809L

#include "protocole.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "etat.h"
#include "journal.h"

/* Écrit la réponse ; une troncature (impossible avec TAILLE_REPONSE, voir
 * LAST) est remplacée par une erreur explicite plutôt qu'une réponse
 * coupée. Retour : 0 si la réponse tient, -1 sinon. */
static int ecrire(char *rep, size_t taille, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

static int ecrire(char *rep, size_t taille, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(rep, taille, fmt, ap);
    va_end(ap);
    if (n >= 0 && (size_t)n < taille)
        return 0;
    if (taille > 0) {
        n = snprintf(rep, taille, "ERR 500 INTERNAL\n");
        if (n < 0 || (size_t)n >= taille)
            rep[0] = '\0';
    }
    return -1;
}

/* Réponse d'erreur 400 + trace dans le journal (sans le contenu client). */
static action_t erreur(const contexte_client_t *ctx, char *rep, size_t taille,
                       const char *motif)
{
    ecrire(rep, taille, "ERR 400 %s\n", motif);
    journaliser("WARN", ctx, "PROTO ERR 400 %s", motif);
    return ACTION_CONTINUER;
}

/* Le mot [debut, debut+lg) vaut-il exactement mot ? */
static int mot_egal(const char *debut, size_t lg, const char *mot)
{
    return lg == strlen(mot) && memcmp(debut, mot, lg) == 0;
}

/* Source : 1 à 32 caractères [A-Za-z0-9_-]. Test ASCII explicite, sans
 * isalnum() (dépend de la locale et exige un unsigned char). */
static int source_valide(const char *s, size_t lg)
{
    if (lg == 0 || lg > ETAT_SOURCE_MAX)
        return 0;
    for (size_t i = 0; i < lg; i++) {
        char c = s[i];
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                 (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok)
            return 0;
    }
    return 1;
}

/* ---- ALERT <niveau> <source> <message> --------------------------------- */
static action_t cmd_alert(const contexte_client_t *ctx, const char *args,
                          char *rep, size_t taille)
{
    if (args == NULL)
        return erreur(ctx, rep, taille, "MISSING_ARG");

    /* Découpage : niveau, source, puis tout le reste = message. */
    const char *niv = args;
    size_t lg_niv = strcspn(niv, " ");
    if (niv[lg_niv] != ' ')
        return erreur(ctx, rep, taille, "MISSING_ARG");
    const char *src = niv + lg_niv + 1;
    size_t lg_src = strcspn(src, " ");
    if (src[lg_src] != ' ')
        return erreur(ctx, rep, taille, "MISSING_ARG");
    const char *msg = src + lg_src + 1;
    if (lg_niv == 0 || lg_src == 0 || msg[0] == '\0')
        return erreur(ctx, rep, taille, "MISSING_ARG");

    niveau_t niveau;
    if (mot_egal(niv, lg_niv, "INFO"))
        niveau = NIVEAU_INFO;
    else if (mot_egal(niv, lg_niv, "WARN"))
        niveau = NIVEAU_WARN;
    else if (mot_egal(niv, lg_niv, "CRIT"))
        niveau = NIVEAU_CRIT;
    else
        return erreur(ctx, rep, taille, "BAD_LEVEL");

    if (!source_valide(src, lg_src))
        return erreur(ctx, rep, taille, "BAD_SOURCE");

    char source[ETAT_SOURCE_MAX + 1];
    memcpy(source, src, lg_src);               /* lg_src <= 32 vérifié */
    source[lg_src] = '\0';

    /* Validation terminée : l'alerte est enregistrée (une seule section
     * critique dans etat.c), PUIS journalisée hors verrou. */
    unsigned long id = etat_enregistrer_alerte(niveau, source, msg);
    if (id == 0) {
        ecrire(rep, taille, "ERR 500 INTERNAL\n");
        return ACTION_CONTINUER;
    }
    /* soc.log : horodatage, id, niveau, source, IP:port, message (sujet).
     * Le message est neutralisé par journaliser() (EX-15). */
    journaliser(etat_nom_niveau(niveau), ctx, "ALERT id=%lu niveau=%s source=%s message=%s",
                id, etat_nom_niveau(niveau), source, msg);
    ecrire(rep, taille, "OK %lu\n", id);
    return ACTION_CONTINUER;
}

/* ---- STATS --------------------------------------------------------------- */
static action_t cmd_stats(const contexte_client_t *ctx, const char *args,
                          char *rep, size_t taille)
{
    if (args != NULL)
        return erreur(ctx, rep, taille, "TOO_MANY_ARGS");

    compteurs_t c;
    etat_lire_compteurs(&c);                  /* instantané sous verrou_etat */
    unsigned actifs = serveur_clients_actifs();   /* verrou_clients, après */
    ecrire(rep, taille, "STATS total=%lu info=%lu warn=%lu crit=%lu actifs=%u\n",
           c.total, c.par_niveau[NIVEAU_INFO], c.par_niveau[NIVEAU_WARN],
           c.par_niveau[NIVEAU_CRIT], actifs);
    return ACTION_CONTINUER;
}

/* ---- LAST <k> (bonus) ------------------------------------------------------ */
static action_t cmd_last(const contexte_client_t *ctx, const char *args,
                         char *rep, size_t taille)
{
    if (args == NULL || args[0] == '\0' || args[0] == ' ')   /* champ vide */
        return erreur(ctx, rep, taille, "MISSING_ARG");
    if (strchr(args, ' ') != NULL)
        return erreur(ctx, rep, taille, "TOO_MANY_ARGS");

    /* strtol accepterait " 3", "+3" et s'arrêterait sur "3abc" : on exige
     * un chiffre en tête et la consommation de toute la chaîne. */
    if (args[0] < '0' || args[0] > '9')
        return erreur(ctx, rep, taille, "BAD_ARG");
    char *fin = NULL;
    errno = 0;
    long k = strtol(args, &fin, 10);
    if (errno != 0 || *fin != '\0' || k < 1 || k > ETAT_LAST_MAX)
        return erreur(ctx, rep, taille, "BAD_ARG");

    alerte_t a[ETAT_LAST_MAX];
    size_t n = etat_dernieres_alertes(a, (size_t)k);

    /* Taille maximale : 10 x (20 + 1 + 4 + 1 + 32 + 1 + 255 + 1) + 4 octets
     * = 3 154 < TAILLE_REPONSE (4 096) : la réponse tient toujours. */
    size_t off = 0;
    for (size_t i = 0; i < n; i++) {
        /* Les octets de contrôle d'un message sont rendus en '?' : rien ne
         * part vers le terminal d'un analyste qui pourrait l'interpréter. */
        for (char *p = a[i].message; *p != '\0'; p++)
            if ((unsigned char)*p < 0x20 || (unsigned char)*p == 0x7f)
                *p = '?';
        if (ecrire(rep + off, taille - off, "%lu %s %s %s\n", a[i].id,
                   etat_nom_niveau(a[i].niveau), a[i].source, a[i].message) < 0) {
            ecrire(rep, taille, "ERR 500 INTERNAL\n");
            return ACTION_CONTINUER;
        }
        off += strlen(rep + off);
    }
    if (ecrire(rep + off, taille - off, "END\n") < 0)
        ecrire(rep, taille, "ERR 500 INTERNAL\n");
    return ACTION_CONTINUER;
}

/* ======================================================================== */
action_t traiter_commande(const contexte_client_t *ctx,
                          const char *ligne,
                          char *reponse, size_t taille)
{
    if (reponse == NULL || taille == 0)
        return ACTION_FERMER;              /* contrat violé : on coupe */
    if (ligne == NULL) {
        ecrire(reponse, taille, "ERR 400 UNKNOWN_CMD\n");
        return ACTION_CONTINUER;
    }

    /* Mot-clé = jusqu'au premier espace ; args = après cet espace, ou NULL
     * s'il n'y a pas d'espace du tout. */
    size_t lg = strcspn(ligne, " ");
    const char *args = ligne[lg] == ' ' ? ligne + lg + 1 : NULL;

    if (mot_egal(ligne, lg, "ALERT"))
        return cmd_alert(ctx, args, reponse, taille);
    if (mot_egal(ligne, lg, "STATS"))
        return cmd_stats(ctx, args, reponse, taille);
    if (mot_egal(ligne, lg, "LAST"))
        return cmd_last(ctx, args, reponse, taille);
    if (mot_egal(ligne, lg, "QUIT")) {
        if (args != NULL)
            return erreur(ctx, reponse, taille, "TOO_MANY_ARGS");
        ecrire(reponse, taille, "BYE\n");
        return ACTION_FERMER;
    }
    return erreur(ctx, reponse, taille, "UNKNOWN_CMD");
}
