/*
 * journal.h — Journalisation thread-safe (EX-15).
 *
 * Responsable : Joseph.
 *
 * Format d'une ligne (fichier soc.log ET stderr) :
 *   2026-12-07T14:03:12 [WARN] s=12 127.0.0.1:51368 BUSY refuse
 *
 * Sécurité :
 *  - un mutex dédié (verrou_journal) sérialise les écritures : deux threads
 *    ne peuvent jamais entrelacer leurs lignes ;
 *  - localtime_r() (réentrante) au lieu de localtime() ;
 *  - tout octet de contrôle (< 0x20, 0x7F) ou non ASCII (>= 0x80) est réécrit
 *    en \xNN : un client ne peut pas injecter "\n2026-... [CRIT] ..." pour
 *    fabriquer une fausse entrée ;
 *  - aucun secret n'est journalisé (le protocole SOC-Collect n'en transporte
 *    pas ; ne jamais ajouter de mot de passe ou de jeton dans un appel).
 *
 * Verrous : journaliser() ne prend QUE verrou_journal et ne doit jamais être
 * appelée en tenant verrou_clients ou verrou_etat (voir etat.h, EX-14).
 */
#ifndef JOURNAL_H
#define JOURNAL_H

#include "commun.h"

#define FICHIER_JOURNAL "soc.log"

/*
 * Ouvre (en ajout) le fichier journal. À appeler une fois dans main() avant
 * la création des threads. Retour : 0 si OK, -1 sinon (errno positionné).
 */
int journal_ouvrir(const char *chemin);

/* Ferme le fichier journal (après la fin de tous les threads). */
void journal_fermer(void);

/*
 * Écrit une ligne horodatée dans le fichier et sur stderr.
 * niveau : "INFO", "WARN", "CRIT", "ERROR"...
 * ctx    : session concernée, ou NULL pour un événement du serveur.
 *
 * Politique en cas d'échec d'écriture du fichier : la ligne est TOUJOURS
 * écrite sur stderr (copie de secours), l'échec est compté
 * (journal_nb_echecs) et signalé une fois sur stderr. Le service continue :
 * on privilégie la disponibilité de la collecte (choix documenté dans
 * docs/SECURITY.md).
 */
void journaliser(const char *niveau, const contexte_client_t *ctx,
                 const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

/* Nombre d'écritures fichier qui ont échoué depuis le démarrage. */
unsigned long journal_nb_echecs(void);

/*
 * Copie src dans dst (taille octets, '\0' compris) en remplaçant chaque
 * octet non imprimable par "\xNN". Tronque proprement si dst est trop petit.
 * Exposée pour les tests unitaires. Retourne la longueur écrite.
 */
size_t journal_neutraliser(char *dst, size_t taille, const char *src);

#endif /* JOURNAL_H */
