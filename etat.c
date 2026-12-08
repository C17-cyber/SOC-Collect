/*
 * etat.c — Implémentation de l'état partagé (EX-04, EX-13, EX-14).
 *
 * Responsable : Samy (alertes, compteurs, tampon circulaire)
 *               Marwan (places clients, limite par IP).
 *
 * Toutes les variables partagées sont static : impossible d'y accéder
 * sans passer par une fonction qui prend le bon verrou.
 * Chaque fonction prend UN seul verrou (voir l'ordre global dans etat.h).
 */
#include "etat.h"

#include <errno.h>
#include <pthread.h>
#include <string.h>

/* ======================= Places clients ================================== */

typedef struct {
    in_addr_t ip;           /* adresse (ordre réseau)                        */
    unsigned  nb;           /* sessions actives depuis cette adresse         */
} compteur_ip_t;

static pthread_mutex_t verrou_clients = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  cond_sessions  = PTHREAD_COND_INITIALIZER;
/* --- protégés par verrou_clients --- */
static unsigned        nb_clients = 0;
static compteur_ip_t   table_ip[MAX_CLIENTS_LIMITE];
static size_t          nb_ip = 0;   /* entrées utilisées dans table_ip        */

/* Recherche linéaire (au plus MAX_CLIENTS_LIMITE entrées). Verrou tenu. */
static compteur_ip_t *chercher_ip(in_addr_t ip)
{
    for (size_t i = 0; i < nb_ip; i++)
        if (table_ip[i].ip == ip)
            return &table_ip[i];
    return NULL;
}

place_t etat_reserver_place(unsigned max_clients, unsigned max_par_ip,
                            struct in_addr ip)
{
    place_t res = PLACE_OK;

    pthread_mutex_lock(&verrou_clients);
    compteur_ip_t *c = chercher_ip(ip.s_addr);

    /* TEST ... */
    if (nb_clients >= max_clients || nb_ip >= MAX_CLIENTS_LIMITE) {
        res = PLACE_PLEIN;
    } else if (max_par_ip > 0 && c != NULL && c->nb >= max_par_ip) {
        res = PLACE_IP_PLEINE;
    } else {
        /* ... ET INCRÉMENT dans la même section critique (check-then-act). */
        nb_clients++;
        if (c == NULL) {
            c = &table_ip[nb_ip++];
            c->ip = ip.s_addr;
            c->nb = 0;
        }
        c->nb++;
    }
    pthread_mutex_unlock(&verrou_clients);
    return res;
}

void etat_liberer_place(struct in_addr ip)
{
    pthread_mutex_lock(&verrou_clients);
    if (nb_clients > 0)
        nb_clients--;

    compteur_ip_t *c = chercher_ip(ip.s_addr);
    if (c != NULL && c->nb > 0 && --c->nb == 0)
        *c = table_ip[--nb_ip];     /* retrait en O(1) : la dernière remonte */

    if (nb_clients == 0)
        pthread_cond_broadcast(&cond_sessions);   /* bonus SIGINT */
    pthread_mutex_unlock(&verrou_clients);
}

unsigned etat_clients_actifs(void)
{
    pthread_mutex_lock(&verrou_clients);
    unsigned n = nb_clients;
    pthread_mutex_unlock(&verrou_clients);
    return n;
}

unsigned etat_attendre_fin_sessions(int delai_s)
{
    struct timespec limite;
    clock_gettime(CLOCK_REALTIME, &limite);
    limite.tv_sec += delai_s;

    pthread_mutex_lock(&verrou_clients);
    /* Boucle obligatoire : un réveil peut être « parasite ». */
    while (nb_clients > 0) {
        int rc = pthread_cond_timedwait(&cond_sessions, &verrou_clients,
                                        &limite);
        if (rc == ETIMEDOUT)
            break;
    }
    unsigned restants = nb_clients;
    pthread_mutex_unlock(&verrou_clients);
    return restants;
}

/* ======================= Alertes ========================================= */

static pthread_mutex_t verrou_etat = PTHREAD_MUTEX_INITIALIZER;
/* --- protégés par verrou_etat --- */
static unsigned long   prochain_id = 1;
static stats_t         stats;                 /* initialisé à zéro (static) */
static alerte_t        anneau[LAST_MAX];      /* tampon circulaire (bonus)   */
static size_t          anneau_debut = 0;      /* indice de la plus ancienne  */
static size_t          anneau_nb = 0;         /* nombre d'éléments valides   */

/* Copie bornée qui termine toujours dst par '\0'. */
static void copier(char *dst, size_t taille, const char *src)
{
    size_t lg = strlen(src);
    if (lg >= taille)
        lg = taille - 1;
    memcpy(dst, src, lg);
    dst[lg] = '\0';
}

unsigned long etat_enregistrer_alerte(niveau_t niveau, const char *source,
                                      const char *adresse,
                                      const char *message)
{
    /* Préparation hors section critique (aucune ressource partagée). */
    alerte_t a;
    a.horodatage = time(NULL);
    a.niveau = niveau;
    copier(a.source, sizeof a.source, source);
    copier(a.adresse, sizeof a.adresse, adresse);
    copier(a.message, sizeof a.message, message);

    pthread_mutex_lock(&verrou_etat);
    a.id = prochain_id++;                 /* id unique : lu et incrémenté   */
    stats.total++;                        /* sous le même verrou que les    */
    stats.par_niveau[niveau]++;           /* compteurs => jamais de doublon */

    size_t pos = (anneau_debut + anneau_nb) % LAST_MAX;
    anneau[pos] = a;
    if (anneau_nb < LAST_MAX)
        anneau_nb++;
    else
        anneau_debut = (anneau_debut + 1) % LAST_MAX;  /* écrase l'ancienne */
    unsigned long id = a.id;
    pthread_mutex_unlock(&verrou_etat);

    return id;
}

void etat_lire_stats(stats_t *out)
{
    pthread_mutex_lock(&verrou_etat);
    *out = stats;                          /* copie atomique vis-à-vis des
                                              autres threads              */
    pthread_mutex_unlock(&verrou_etat);
}

size_t etat_dernieres_alertes(alerte_t *dest, size_t k)
{
    if (k > LAST_MAX)
        k = LAST_MAX;

    pthread_mutex_lock(&verrou_etat);
    if (k > anneau_nb)
        k = anneau_nb;
    size_t premier = anneau_nb - k;        /* on saute les plus anciennes */
    for (size_t i = 0; i < k; i++)
        dest[i] = anneau[(anneau_debut + premier + i) % LAST_MAX];
    pthread_mutex_unlock(&verrou_etat);

    return k;
}

const char *etat_nom_niveau(niveau_t niveau)
{
    static const char *const noms[NB_NIVEAUX] = { "INFO", "WARN", "CRIT" };
    return ((unsigned)niveau < NB_NIVEAUX) ? noms[niveau] : "?";
}
