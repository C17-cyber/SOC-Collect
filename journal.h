/*
 * journal.h — Journalisation thread-safe (EX-15).
 *
 * Responsable : Joseph (implémentation dans journal.c, à écrire).
 * Utilisateur : serveur.c (Marwan) appelle ces trois fonctions.
 *
 * CONTRAT D'INTERFACE : les signatures ci-dessous sont utilisées par le
 * socle réseau et ne doivent pas changer sans accord de l'équipe. Joseph
 * peut ajouter d'autres fonctions (par exemple pour ses tests).
 *
 * Exigences du sujet (EX-15) que journal.c devra respecter :
 *  - fonction thread-safe, protégée par son propre mutex ;
 *  - écriture dans un fichier ET sur stderr ;
 *  - horodatage via une fonction réentrante ;
 *  - contenu fourni par le client neutralisé (aucune fausse ligne possible) ;
 *  - aucun secret journalisé ;
 *  - politique documentée en cas d'échec d'écriture.
 *
 * Tant que journal.c n'existe pas, le Makefile compile stubs/journal_stub.c
 * (version temporaire minimale, sur stderr uniquement).
 */
#ifndef JOURNAL_H
#define JOURNAL_H

#include "commun.h"

#define FICHIER_JOURNAL "soc.log"

/* Ouvre le journal. Appelée une fois dans main() avant la création des
 * threads. Retour : 0 si OK, -1 sinon (errno positionné). */
int journal_ouvrir(const char *chemin);

/* Ferme le journal (après la fin de toutes les sessions). */
void journal_fermer(void);

/*
 * Journalise un événement.
 * niveau : "INFO", "WARN", "CRIT", "ERROR"...
 * ctx    : session concernée (IP:port, numéro de session), ou NULL pour un
 *          événement du serveur.
 * fmt    : format printf.
 */
void journaliser(const char *niveau, const contexte_client_t *ctx,
                 const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#endif /* JOURNAL_H */
