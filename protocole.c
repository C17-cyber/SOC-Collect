/*
 * protocole.c — Commandes métier ALERT, STATS, QUIT et LAST (bonus).
 *
 * Responsable : Samy.
 * Exigences   : EX-11 (analyse stricte), EX-13 (état via etat.c).
 *
 * Analyse sans strtok (non réentrante) ni atoi : la ligne est copiée dans
 * un tampon local au thread puis découpée par mot_suivant(), qui coupe sur
 * UN espace. Les nombres sont convertis par strtol avec contrôle complet.
 * Aucune fonction de ce fichier ne prend de verrou elle-même : l'état est
 * lu ou modifié via etat.c, et journaliser() est appelée hors verrou.
 */
#include "protocole.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "etat.h"
#include "journal.h"

#define LONGUEUR_SOURCE_MAX  32

/*
 * Écrit une réponse formatée dans reponse. En cas de troncature (ne devrait
 * jamais arriver avec TAILLE_REPONSE), on remplace par une erreur courte
 * plutôt que d'envoyer une réponse coupée.
 */
static void ecrire(char *reponse, size_t taille, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

static void ecrire(char *reponse, size_t taille, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(reponse, taille, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= taille)
        snprintf(reponse, taille, "ERR 500 INTERNAL\n");
}

/* Répond une erreur de protocole et la trace dans le journal. */
static action_t erreur(const contexte_client_t *ctx, const char *ligne,
                       char *reponse, size_t taille,
                       int code, const char *motif)
{
    ecrire(reponse, taille, "ERR %d %s\n", code, motif);
    journaliser("WARN", ctx, "PROTO ERR %d %s ligne=%s", code, motif, ligne);
    return ACTION_CONTINUER;
}

/*
 * Renvoie le prochain mot de *curseur et avance le curseur après l'espace
 * séparateur. Renvoie NULL en fin de ligne. Un double espace produit un mot
 * vide (""), que les appelants traitent comme un argument manquant.
 */
static char *mot_suivant(char **curseur)
{
    char *debut = *curseur;
    if (*debut == '\0')
        return NULL;

    char *espace = strchr(debut, ' ');
    if (espace != NULL) {
        *espace = '\0';
        *curseur = espace + 1;
    } else {
        *curseur = debut + strlen(debut);
    }
    return debut;
}

/* "INFO" / "WARN" / "CRIT" -> niveau. Retourne -1 si inconnu. */
static int analyser_niveau(const char *mot, niveau_t *niveau)
{
    for (int n = 0; n < NB_NIVEAUX; n++) {
        if (strcmp(mot, etat_nom_niveau((niveau_t)n)) == 0) {
            *niveau = (niveau_t)n;
            return 0;
        }
    }
    return -1;
}

/* Source : 1 à 32 caractères parmi [A-Za-z0-9_-] (comparaisons ASCII
 * explicites : pas de dépendance à la locale). */
static int source_valide(const char *s)
{
    size_t lg = strlen(s);
    if (lg < 1 || lg > LONGUEUR_SOURCE_MAX)
        return 0;
    for (size_t i = 0; i < lg; i++) {
        char c = s[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
              || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok)
            return 0;
    }
    return 1;
}

/* "ip:port" du client, ou "-" hors réseau (tests unitaires). */
static void formater_adresse(const contexte_client_t *ctx,
                             char *dst, size_t taille)
{
    char ip[INET_ADDRSTRLEN];
    if (ctx == NULL
        || inet_ntop(AF_INET, &ctx->adr.sin_addr, ip, sizeof ip) == NULL) {
        snprintf(dst, taille, "-");
        return;
    }
    snprintf(dst, taille, "%s:%u", ip, (unsigned)ntohs(ctx->adr.sin_port));
}

/* ---------------------------- ALERT ------------------------------------ */
static action_t cmd_alert(const contexte_client_t *ctx, const char *ligne,
                          char *args, char *reponse, size_t taille)
{
    char *mot_niveau = mot_suivant(&args);
    if (mot_niveau == NULL || *mot_niveau == '\0')
        return erreur(ctx, ligne, reponse, taille, 400, "MISSING_ARG");

    niveau_t niveau;
    if (analyser_niveau(mot_niveau, &niveau) != 0)
        return erreur(ctx, ligne, reponse, taille, 400, "BAD_LEVEL");

    char *source = mot_suivant(&args);
    if (source == NULL || *source == '\0')
        return erreur(ctx, ligne, reponse, taille, 400, "MISSING_ARG");
    if (!source_valide(source))
        return erreur(ctx, ligne, reponse, taille, 400, "BAD_SOURCE");

    /* Le message est tout le reste de la ligne, espaces compris. */
    const char *message = args;
    if (*message == '\0')
        return erreur(ctx, ligne, reponse, taille, 400, "MISSING_ARG");

    char adresse[TAILLE_ADRESSE];
    formater_adresse(ctx, adresse, sizeof adresse);

    /* 1) Mise à jour atomique de l'état (verrou_etat pris puis relâché). */
    unsigned long id = etat_enregistrer_alerte(niveau, source, adresse,
                                               message);
    /* 2) Journalisation APRÈS relâchement (jamais deux verrous tenus).
     *    Le message est neutralisé par journaliser(). */
    journaliser(etat_nom_niveau(niveau), ctx, "ALERT id=%lu source=%s msg=%s",
                id, source, message);

    ecrire(reponse, taille, "OK %lu\n", id);
    return ACTION_CONTINUER;
}

/* ---------------------------- STATS ------------------------------------ */
static action_t cmd_stats(char *reponse, size_t taille)
{
    stats_t s;
    etat_lire_stats(&s);                     /* verrou_etat, puis relâché   */
    unsigned actifs = etat_clients_actifs(); /* verrou_clients, puis relâché */

    ecrire(reponse, taille,
           "STATS total=%lu info=%lu warn=%lu crit=%lu actifs=%u\n",
           s.total, s.par_niveau[NIVEAU_INFO], s.par_niveau[NIVEAU_WARN],
           s.par_niveau[NIVEAU_CRIT], actifs);
    return ACTION_CONTINUER;
}

/* ---------------------------- LAST (bonus) ----------------------------- */

/* Remplace les caractères de contrôle par '?' : la réponse reste une ligne
 * unique et ne peut pas piloter le terminal de l'analyste. */
static void assainir(char *s)
{
    for (; *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;
        if (c < 0x20 || c == 0x7F)
            *s = '?';
    }
}

static action_t cmd_last(const contexte_client_t *ctx, const char *ligne,
                         char *args, char *reponse, size_t taille)
{
    char *mot_k = mot_suivant(&args);
    if (mot_k == NULL || *mot_k == '\0')
        return erreur(ctx, ligne, reponse, taille, 400, "MISSING_ARG");
    if (*args != '\0')
        return erreur(ctx, ligne, reponse, taille, 400, "TOO_MANY_ARGS");

    /* strtol contrôlé : tout le mot doit être un nombre, sans débordement,
     * dans [1, LAST_MAX]. */
    char *fin = NULL;
    errno = 0;
    long k = strtol(mot_k, &fin, 10);
    if (errno != 0 || fin == mot_k || *fin != '\0' || k < 1 || k > LAST_MAX)
        return erreur(ctx, ligne, reponse, taille, 400, "BAD_ARG");

    alerte_t alertes[LAST_MAX];
    size_t nb = etat_dernieres_alertes(alertes, (size_t)k);

    size_t pos = 0;
    reponse[0] = '\0';
    for (size_t i = 0; i < nb; i++) {
        char date[32] = "?";
        struct tm tm_local;
        if (localtime_r(&alertes[i].horodatage, &tm_local) != NULL)
            strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%S", &tm_local);
        assainir(alertes[i].message);

        int n = snprintf(reponse + pos, taille - pos, "#%lu %s %s %s %s %s\n",
                         alertes[i].id, date,
                         etat_nom_niveau(alertes[i].niveau),
                         alertes[i].source, alertes[i].adresse,
                         alertes[i].message);
        if (n < 0 || (size_t)n >= taille - pos) {
            ecrire(reponse, taille, "ERR 500 INTERNAL\n");
            return ACTION_CONTINUER;
        }
        pos += (size_t)n;
    }
    int n = snprintf(reponse + pos, taille - pos, "END\n");
    if (n < 0 || (size_t)n >= taille - pos)
        ecrire(reponse, taille, "ERR 500 INTERNAL\n");
    return ACTION_CONTINUER;
}

/* ---------------------------- Aiguillage ------------------------------- */
action_t traiter_commande(const contexte_client_t *ctx,
                          const char *ligne,
                          char *reponse, size_t taille)
{
    if (reponse == NULL || taille == 0)
        return ACTION_FERMER;               /* contrat violé : on coupe */

    /* Copie locale modifiable (le découpage écrit des '\0'). */
    char copie[MAX_LIGNE];
    size_t lg = strlen(ligne);
    if (lg >= sizeof copie)
        return erreur(ctx, "(ligne trop longue)", reponse, taille,
                      413, "LINE_TOO_LONG");
    memcpy(copie, ligne, lg + 1);

    char *curseur = copie;
    char *cmd = mot_suivant(&curseur);
    if (cmd == NULL)                        /* ligne vide */
        return erreur(ctx, ligne, reponse, taille, 400, "UNKNOWN_CMD");

    if (strcmp(cmd, "ALERT") == 0)
        return cmd_alert(ctx, ligne, curseur, reponse, taille);

    if (strcmp(cmd, "STATS") == 0) {
        if (*curseur != '\0')
            return erreur(ctx, ligne, reponse, taille, 400, "TOO_MANY_ARGS");
        return cmd_stats(reponse, taille);
    }

    if (strcmp(cmd, "QUIT") == 0) {
        if (*curseur != '\0')
            return erreur(ctx, ligne, reponse, taille, 400, "TOO_MANY_ARGS");
        ecrire(reponse, taille, "BYE\n");
        return ACTION_FERMER;
    }

    if (strcmp(cmd, "LAST") == 0)
        return cmd_last(ctx, ligne, curseur, reponse, taille);

    return erreur(ctx, ligne, reponse, taille, 400, "UNKNOWN_CMD");
}
