/*
 * etat.h — État partagé du thème A et son mutex (EX-13, EX-14).
 *
 * Responsable : Samy. Seul protocole.c utilise ce module : le socle réseau
 * n'en dépend pas.
 *
 * Données partagées (toutes static dans etat.c, EX-13) :
 *   - le dernier identifiant attribué (séquentiel global, à partir de 1) ;
 *   - le nombre total d'alertes et le nombre par niveau ;
 *   - un tampon circulaire des ETAT_LAST_MAX dernières alertes (bonus LAST).
 * Elles ne sont lues ou modifiées que par les fonctions ci-dessous, qui
 * prennent verrou_etat et le relâchent avant de retourner.
 *
 * ============================ ORDRE DES VERROUS ============================
 * Verrous du projet (EX-14) :
 *   1. verrou_clients  serveur.c : places de connexion (EX-04)
 *   2. verrou_etat     etat.c    : identifiants, compteurs, historique
 *   3. g_mutex         journal.c : écriture d'une ligne de journal
 *
 * Ordre global : verrou_clients -> verrou_etat -> g_mutex. Un thread qui
 * devrait tenir deux verrous les prendrait dans cet ordre. En pratique,
 * AUCUN chemin ne tient deux verrous en même temps :
 *   - les fonctions de etat.c n'appellent, sous verrou_etat, que des copies
 *     en mémoire : ni journaliser(), ni serveur_clients_actifs(), ni E/S ;
 *   - protocole.c appelle journaliser() et serveur_clients_actifs() APRÈS
 *     avoir relâché verrou_etat (ces fonctions prennent leur propre verrou) ;
 *   - serveur.c ne tient jamais verrou_clients pendant un appel à un autre
 *     module ; journal.c ne prend aucun autre verrou sous g_mutex.
 * Aucun cycle d'attente n'est donc possible : pas d'interblocage.
 * Aucun appel bloquant (recv, send, sleep, disque) sous verrou_etat (EX-13).
 * ===========================================================================
 */
#ifndef ETAT_H
#define ETAT_H

#include <stddef.h>

#include "commun.h"

#define ETAT_SOURCE_MAX  32          /* <source> : 1 à 32 caractères      */
#define ETAT_LAST_MAX    10          /* LAST <k> : k <= 10 (sujet)         */

/* Niveaux d'alerte du thème A, dans l'ordre de gravité. */
typedef enum {
    NIVEAU_INFO = 0,
    NIVEAU_WARN,
    NIVEAU_CRIT,
    NB_NIVEAUX
} niveau_t;

/* Une alerte acceptée (copie conservée pour LAST). */
typedef struct {
    unsigned long id;
    niveau_t      niveau;
    char          source[ETAT_SOURCE_MAX + 1];
    char          message[MAX_LIGNE];      /* une ligne entière y tient */
} alerte_t;

/* Instantané des compteurs, copié sous un seul verrou : cohérent. */
typedef struct {
    unsigned long total;
    unsigned long par_niveau[NB_NIVEAUX];
} compteurs_t;

/*
 * Enregistre une alerte DÉJÀ VALIDÉE par protocole.c : attribue l'identifiant
 * suivant, met à jour les compteurs et l'historique, le tout dans une seule
 * section critique (test + attribution + mise à jour). Deux sondes
 * simultanées obtiennent donc toujours deux identifiants différents.
 * source et message sont copiés (tronqués à leur taille si besoin).
 * Retour : l'identifiant attribué (>= 1), ou 0 si niveau/arguments invalides
 * (aucun compteur n'est alors modifié).
 */
unsigned long etat_enregistrer_alerte(niveau_t niveau, const char *source,
                                      const char *message);

/* Copie les compteurs courants dans *out (instantané cohérent). */
void etat_lire_compteurs(compteurs_t *out);

/*
 * Copie au plus k (<= ETAT_LAST_MAX) des dernières alertes dans dst, de la
 * plus ancienne à la plus récente. Retour : nombre d'alertes copiées
 * (moins de k s'il y en a moins).
 */
size_t etat_dernieres_alertes(alerte_t *dst, size_t k);

/* Nom d'un niveau ("INFO", "WARN", "CRIT"), ou "?" s'il est invalide. */
const char *etat_nom_niveau(niveau_t niveau);

#endif /* ETAT_H */
