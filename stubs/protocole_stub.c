/*
 * stubs/protocole_stub.c — TEMPORAIRE. Ne contient AUCUNE logique métier.
 *
 * Permet de compiler et de tester le socle réseau tant que protocole.c
 * (Samy) n'existe pas. Le Makefile l'abandonne automatiquement dès qu'un
 * fichier protocole.c est présent à la racine : il n'y a rien à modifier
 * ni à supprimer pour l'intégration.
 *
 * Toute ligne reçoit « ERR 501 NOT_IMPLEMENTED » ; la session continue.
 */
#include <stdio.h>

#include "protocole.h"

action_t traiter_commande(const contexte_client_t *ctx,
                          const char *ligne,
                          char *reponse, size_t taille)
{
    (void)ctx;
    (void)ligne;
    snprintf(reponse, taille, "ERR 501 NOT_IMPLEMENTED\n");
    return ACTION_CONTINUER;
}
