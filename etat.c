/*
 * etat.c — État partagé du thème A (EX-13). Voir etat.h pour l'ordre des
 * verrous (EX-14).
 *
 * Toutes les données sont static : aucun autre fichier ne peut y accéder
 * sans passer par les fonctions ci-dessous. Chaque fonction prend
 * verrou_etat, ne fait que des lectures/copies en mémoire, puis le relâche :
 * section critique courte, sans appel bloquant ni autre verrou.
 */
#define _POSIX_C_SOURCE 200809L

#include "etat.h"

#include <pthread.h>
#include <string.h>

static pthread_mutex_t verrou_etat = PTHREAD_MUTEX_INITIALIZER;

static unsigned long dernier_id = 0;                  /* 0 : aucune alerte */
static unsigned long nb_par_niveau[NB_NIVEAUX];       /* zéro (static)     */
static alerte_t      historique[ETAT_LAST_MAX];       /* tampon circulaire */

/* Copie bornée, toujours terminée par '\0' (pas de strncpy : il ne
 * termine pas la chaîne quand la source est trop longue). */
static void copier(char *dst, size_t taille, const char *src)
{
    size_t n = strlen(src);
    if (n >= taille)
        n = taille - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

unsigned long etat_enregistrer_alerte(niveau_t niveau, const char *source,
                                      const char *message)
{
    if ((unsigned)niveau >= NB_NIVEAUX || source == NULL || message == NULL)
        return 0;

    /* Préparation hors verrou : la section critique ne fait que l'essentiel. */
    alerte_t a;
    a.niveau = niveau;
    copier(a.source, sizeof a.source, source);
    copier(a.message, sizeof a.message, message);

    pthread_mutex_lock(&verrou_etat);
    a.id = ++dernier_id;                       /* attribution + incrément */
    nb_par_niveau[niveau]++;
    historique[(a.id - 1) % ETAT_LAST_MAX] = a;
    pthread_mutex_unlock(&verrou_etat);

    return a.id;
}

void etat_lire_compteurs(compteurs_t *out)
{
    if (out == NULL)
        return;
    pthread_mutex_lock(&verrou_etat);
    /* total = dernier_id : chaque alerte acceptée reçoit exactement un id,
     * donc total == info + warn + crit dans tout instantané. */
    out->total = dernier_id;
    for (int i = 0; i < NB_NIVEAUX; i++)
        out->par_niveau[i] = nb_par_niveau[i];
    pthread_mutex_unlock(&verrou_etat);
}

size_t etat_dernieres_alertes(alerte_t *dst, size_t k)
{
    if (dst == NULL)
        return 0;
    if (k > ETAT_LAST_MAX)
        k = ETAT_LAST_MAX;

    pthread_mutex_lock(&verrou_etat);
    size_t n = dernier_id < k ? (size_t)dernier_id : k;
    /* Les n dernières : identifiants dernier_id - n + 1 .. dernier_id. */
    for (size_t i = 0; i < n; i++) {
        unsigned long id = dernier_id - n + 1 + i;
        dst[i] = historique[(id - 1) % ETAT_LAST_MAX];
    }
    pthread_mutex_unlock(&verrou_etat);
    return n;
}

const char *etat_nom_niveau(niveau_t niveau)
{
    static const char *const noms[NB_NIVEAUX] = { "INFO", "WARN", "CRIT" };
    return (unsigned)niveau < NB_NIVEAUX ? noms[niveau] : "?";
}
