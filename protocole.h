/*
 * protocole.h — Analyse et traitement des commandes SOC-Collect (thème A).
 *
 * Responsable : Samy.
 *
 * C'est le CONTRAT D'INTERFACE fixé en J0 entre la partie réseau (Marwan)
 * et la partie métier (Samy) : une seule fonction, testable sans socket
 * (voir tests/test_protocole.c).
 *
 * Protocole (une commande par ligne, mots séparés par UN espace) :
 *   ALERT <INFO|WARN|CRIT> <source> <message>  -> OK <id>
 *   STATS                                      -> STATS total=.. info=.. warn=.. crit=.. actifs=..
 *   QUIT                                       -> BYE (puis fermeture)
 *   LAST <k>   (bonus, 1 <= k <= 10)           -> k lignes "#<id> ..." puis END
 * Erreurs : voir docs/PROTOCOL.md.
 */
#ifndef PROTOCOLE_H
#define PROTOCOLE_H

#include <stddef.h>
#include "commun.h"

typedef enum { ACTION_CONTINUER, ACTION_FERMER } action_t;

/* Traite une ligne complète (sans '\n'), écrit la réponse
 * (terminée par '\n') dans reponse, sans dépasser taille. */
action_t traiter_commande(const contexte_client_t *ctx,
                          const char *ligne,
                          char *reponse, size_t taille);

#endif /* PROTOCOLE_H */
