/*
 * etat.h — État partagé du thème A et ses mutex (EX-13, EX-14).
 *
 * Responsable : Samy. Ce fichier et etat.c sont À ÉCRIRE par Samy ; il est
 * libre d'en définir les types et les fonctions d'accès. Seul protocole.c
 * l'utilise : le socle réseau n'en dépend pas.
 *
 * ============================ ORDRE DES VERROUS ============================
 * EX-14 : à rédiger par Samy et à faire relire par l'équipe.
 * Verrous déjà présents dans le projet :
 *   - verrou_clients : serveur.c (Marwan), places de connexion (EX-04) ;
 *     jamais tenu pendant un appel à une autre fonction du projet.
 *   - verrou du journal : journal.c (Joseph).
 * À compléter : verrou(s) de l'état métier, ordre global, règles.
 * ===========================================================================
 *
 * Besoins fonctionnels (sujet, thème A) que l'interface devra couvrir :
 *   - enregistrer une alerte et obtenir son identifiant séquentiel global,
 *     unique même si plusieurs sondes envoient en même temps (test T7) ;
 *   - lire des compteurs cohérents par niveau (STATS) ;
 *   - (bonus) restituer les dernières alertes (LAST <k>).
 * Toute donnée partagée doit être static dans etat.c et n'être accessible
 * que par des fonctions d'accès (EX-13).
 */
#ifndef ETAT_H
#define ETAT_H

#include "commun.h"

/* À compléter par Samy. */

#endif /* ETAT_H */
