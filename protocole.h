/*
 * protocole.h — Contrat d'interface entre le réseau et le métier (sujet, 5).
 *
 * Responsable : Samy (implémentation dans protocole.c, à écrire).
 * Utilisateur : serveur.c (Marwan) appelle traiter_commande() pour chaque
 *               ligne complète reçue.
 *
 * Cette signature est imposée par le sujet : ne pas la modifier.
 * Elle doit être testable sans socket (petit main de test).
 *
 * Protocole du thème A (sujet, partie 1) :
 *   ALERT <INFO|WARN|CRIT> <source> <message>  -> OK <id>
 *   STATS                                      -> compteurs par niveau
 *   QUIT                                       -> BYE, puis fermeture
 *   LAST <k>                                   -> bonus facultatif
 * Commande inconnue ou malformée : erreur explicite, session maintenue
 * (conventions communes et EX-11). Spécification : docs/PROTOCOL.md.
 *
 * Côté serveur (déjà en place) :
 *  - la ligne reçue ne contient ni '\n' final, ni '\r' final, ni octet nul ;
 *  - la réponse est envoyée telle quelle avec envoyer_tout() ;
 *  - ACTION_FERMER ferme la session après l'envoi de la réponse.
 * Le nombre de sessions actives est disponible via serveur_clients_actifs()
 * (commun.h).
 *
 * Implémentation : protocole.c (commandes, EX-11) et etat.c (état partagé,
 * EX-13 ; ordre des verrous EX-14 en tête de etat.h).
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
