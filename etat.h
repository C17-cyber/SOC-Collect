/*
 * etat.h — État partagé de SOC-Collect et ses mutex (EX-04, EX-13, EX-14).
 *
 * Responsable : Samy (état métier) — Marwan (places clients).
 *
 * ============================ ORDRE DES VERROUS ============================
 * EX-14. Le programme possède exactement trois mutex :
 *
 *     verrou_clients  ->  verrou_etat  ->  verrou_journal
 *     (etat.c)            (etat.c)         (journal.c)
 *
 * Règle 1 (appliquée partout) : on ne tient JAMAIS deux verrous en même
 *         temps. Chaque fonction ci-dessous prend un seul verrou, fait une
 *         copie ou une mise à jour en mémoire, puis le relâche avant de
 *         retourner. journaliser() est toujours appelée APRÈS le relâchement.
 * Règle 2 (garde-fou) : si une évolution future devait imbriquer deux
 *         verrous, ce serait obligatoirement dans l'ordre ci-dessus.
 *         Respecter un ordre global unique rend l'interblocage impossible.
 * Règle 3 (EX-13) : aucun appel bloquant (recv, send, sleep, écriture
 *         disque) à l'intérieur de ces sections critiques.
 * ===========================================================================
 *
 * Toutes les lectures et écritures de l'état passent par ces fonctions :
 * aucune variable partagée n'est visible hors de etat.c (elles sont static).
 */
#ifndef ETAT_H
#define ETAT_H

#include <stddef.h>
#include <time.h>
#include <netinet/in.h>
#include "commun.h"

/* ------------------------------------------------------------------------ */
/* Places de connexion (verrou_clients)                                     */
/* ------------------------------------------------------------------------ */

typedef enum {
    PLACE_OK = 0,        /* place réservée : le thread peut être créé       */
    PLACE_PLEIN,         /* MAX_CLIENTS atteint -> BUSY                      */
    PLACE_IP_PLEINE      /* bonus : limite par adresse IP atteinte -> BUSY   */
} place_t;

/*
 * Check-then-act ATOMIQUE (EX-04) : test ET incrément du compteur dans la
 * même section critique. max_par_ip = 0 désactive la limite par IP (bonus).
 */
place_t etat_reserver_place(unsigned max_clients, unsigned max_par_ip,
                            struct in_addr ip);

/* Libère une place (appelé une seule fois, au point de sortie du thread). */
void etat_liberer_place(struct in_addr ip);

/* Nombre de sessions actives (valeur cohérente, lue sous verrou). */
unsigned etat_clients_actifs(void);

/*
 * Bonus SIGINT : attend que toutes les sessions soient terminées, au plus
 * delai_s secondes. Retourne le nombre de sessions encore actives (0 = OK).
 */
unsigned etat_attendre_fin_sessions(int delai_s);

/* ------------------------------------------------------------------------ */
/* Alertes (verrou_etat)                                                    */
/* ------------------------------------------------------------------------ */

typedef enum { NIVEAU_INFO = 0, NIVEAU_WARN, NIVEAU_CRIT, NB_NIVEAUX } niveau_t;

#define TAILLE_SOURCE   33      /* 32 caractères + '\0'                      */
#define TAILLE_ADRESSE  24      /* "255.255.255.255:65535" + '\0'            */
#define LAST_MAX        10      /* bonus : capacité du tampon circulaire     */

/* Copie d'une alerte conservée dans le tampon circulaire (bonus LAST). */
typedef struct {
    unsigned long id;
    time_t        horodatage;
    niveau_t      niveau;
    char          source[TAILLE_SOURCE];
    char          adresse[TAILLE_ADRESSE];
    char          message[MAX_LIGNE];
} alerte_t;

/* Instantané cohérent des compteurs (tous lus sous le même verrou). */
typedef struct {
    unsigned long total;
    unsigned long par_niveau[NB_NIVEAUX];
} stats_t;

/*
 * Enregistre une alerte : attribue l'identifiant séquentiel global, met à
 * jour les compteurs et le tampon circulaire, le tout dans UNE section
 * critique. Deux sondes simultanées ne peuvent donc jamais obtenir le même
 * id. Retourne l'id attribué (>= 1).
 */
unsigned long etat_enregistrer_alerte(niveau_t niveau, const char *source,
                                      const char *adresse,
                                      const char *message);

/* Copie les compteurs dans *out. */
void etat_lire_stats(stats_t *out);

/*
 * Bonus LAST : copie au plus k alertes (k <= LAST_MAX), de la plus ancienne
 * à la plus récente, dans dest. Retourne le nombre copié.
 */
size_t etat_dernieres_alertes(alerte_t *dest, size_t k);

/* Texte d'un niveau ("INFO", "WARN", "CRIT"). */
const char *etat_nom_niveau(niveau_t niveau);

#endif /* ETAT_H */
