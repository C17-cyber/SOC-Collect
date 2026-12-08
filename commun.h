/*
 * commun.h — Constantes et types partagés par tous les modules de SOC-Collect.
 *
 * Responsable : Marwan (architecture / contrat d'interface).
 *
 * Ce fichier ne contient AUCUNE fonction : uniquement les constantes du
 * protocole et la structure contexte_client_t imposée par EX-03.
 */
#ifndef COMMUN_H
#define COMMUN_H

#include <netinet/in.h>   /* struct sockaddr_in */

/* ---- Identité du service (EX-05) ------------------------------------- */
#define NOM_SERVICE          "SOC-Collect"

/* ---- Paramètres réseau (EX-01, EX-02) -------------------------------- */
#define PORT_DEFAUT          7000
#define PORT_MIN             1024
#define PORT_MAX             65535
#define MAX_CLIENTS_DEFAUT   4
#define MAX_CLIENTS_LIMITE   1024   /* borne haute acceptée en argument   */
#define BACKLOG              16     /* file d'attente de listen()         */

/* ---- Flux TCP (EX-06, EX-07) ----------------------------------------- */
#define MAX_LIGNE            256    /* taille max d'une ligne, '\n' compris */
#define MAX_DEPASSEMENTS     3      /* 3e ligne trop longue => fermeture   */

/* Taille du tampon de réponse : une ligne simple tient dans MAX_LIGNE,
 * mais LAST <k> (bonus) peut renvoyer jusqu'à 10 alertes + "END". */
#define TAILLE_REPONSE       4096

/* ---- Délais (EX-10) --------------------------------------------------- */
#define DELAI_INACTIVITE_S   60     /* connexion muette => ERR 408         */
#define DELAI_ENVOI_S        10     /* client qui ne lit plus => abandon   */

/*
 * Contexte d'une session client (structure imposée par EX-03).
 * Allouée sur le tas par le thread principal, libérée par le thread client
 * (gerer_client) à son unique point de sortie.
 */
typedef struct {
    int                fd;          /* socket de service                  */
    struct sockaddr_in adr;         /* IP:port du client (journal)        */
    unsigned long      id_session;  /* numéro unique de session           */
} contexte_client_t;

/*
 * Nombre de sessions actives, lu sous verrou_clients. Fourni par serveur.c
 * (Marwan) ; utilisable par le protocole pour le champ actifs= de STATS.
 */
unsigned serveur_clients_actifs(void);

#endif /* COMMUN_H */
