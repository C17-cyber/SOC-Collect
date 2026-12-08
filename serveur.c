/*
 * serveur.c — Serveur TCP multithread SOC-Collect : main(), socket d'écoute,
 * boucle accept(), contrôle de MAX_CLIENTS et cycle de vie des sessions.
 *
 * Responsable : Marwan.
 * Exigences   : EX-01 à EX-05, EX-07, EX-09, EX-10, EX-12 ;
 *               bonus : arrêt propre sur SIGINT, limite par adresse IP.
 *
 * Usage : ./serveur [port] [max_clients] [max_par_ip]
 *         port        : 1024..65535            (défaut 7000)
 *         max_clients : 1..1024                (défaut 4)
 *         max_par_ip  : 0..max_clients, 0 = pas de limite par IP (défaut 0)
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "commun.h"
#include "journal.h"
#include "net_util.h"
#include "protocole.h"

/* ======================= Places de connexion (EX-04) ====================
 * Contrôle de MAX_CLIENTS (sujet 2.1 : rôle de serveur.c). verrou_clients
 * est le SEUL verrou de ce fichier ; il n'est jamais tenu pendant un appel
 * bloquant ni pendant journaliser(). Variables static : accès uniquement
 * par les fonctions ci-dessous. */

typedef enum {
    PLACE_OK = 0,        /* place réservée : le thread peut être créé       */
    PLACE_PLEIN,         /* MAX_CLIENTS atteint -> BUSY                      */
    PLACE_IP_PLEINE      /* bonus : limite par adresse IP atteinte -> BUSY   */
} place_t;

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

static place_t reserver_place(unsigned max_clients, unsigned max_par_ip,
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

static void liberer_place(struct in_addr ip)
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

unsigned serveur_clients_actifs(void)
{
    pthread_mutex_lock(&verrou_clients);
    unsigned n = nb_clients;
    pthread_mutex_unlock(&verrou_clients);
    return n;
}

static unsigned attendre_fin_sessions(int delai_s)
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

/* ---- Arrêt propre (bonus) ------------------------------------------------
 * Le gestionnaire de signal ne fait que des opérations « async-signal-safe »
 * (POSIX) : écrire un volatile sig_atomic_t et appeler shutdown(). shutdown()
 * sur la socket d'écoute réveille accept(), même si le signal est arrivé
 * juste AVANT l'appel à accept() (pas de fenêtre de course). */
static volatile sig_atomic_t arret_demande = 0;
static volatile sig_atomic_t fd_ecoute_signal = -1;

static void sur_signal_arret(int sig)
{
    (void)sig;
    int errno_sauve = errno;          /* un handler ne doit pas modifier errno */
    arret_demande = 1;
    if (fd_ecoute_signal >= 0)
        shutdown(fd_ecoute_signal, SHUT_RDWR);
    errno = errno_sauve;
}

/* Paramètres lus une fois dans main(), puis seulement lus : pas de verrou. */
static unsigned max_clients = MAX_CLIENTS_DEFAUT;
static unsigned max_par_ip = 0;

/* ------------------------------------------------------------------------ */

/* Conversion stricte (EX-01, EX-11) : pas de atoi. */
static int lire_entier(const char *texte, long min, long max, long *valeur)
{
    char *fin = NULL;
    errno = 0;
    long v = strtol(texte, &fin, 10);
    if (errno != 0 || fin == texte || *fin != '\0' || v < min || v > max)
        return -1;
    *valeur = v;
    return 0;
}

static void usage(const char *prog)
{
    fprintf(stderr,
            "Usage : %s [port] [max_clients] [max_par_ip]\n"
            "  port        %d..%d (defaut %d)\n"
            "  max_clients 1..%d (defaut %d)\n"
            "  max_par_ip  0..max_clients, 0 = illimite (defaut 0, bonus)\n",
            prog, PORT_MIN, PORT_MAX, PORT_DEFAUT,
            MAX_CLIENTS_LIMITE, MAX_CLIENTS_DEFAUT);
}

/* Pose les délais de réception (EX-10) et d'émission sur la socket. */
static int poser_delais(int fd)
{
    struct timeval rcv = { .tv_sec = DELAI_INACTIVITE_S, .tv_usec = 0 };
    struct timeval snd = { .tv_sec = DELAI_ENVOI_S, .tv_usec = 0 };
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rcv, sizeof rcv) < 0)
        return -1;
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &snd, sizeof snd) < 0)
        return -1;
    return 0;
}

/* ======================================================================== */
/* Thread client (EX-03, EX-07, EX-10, EX-12)                               */
/* ======================================================================== */
void *gerer_client(void *arg)
{
    contexte_client_t *ctx = arg;
    tampon_ligne_t tl = { .len = 0 };
    char ligne[MAX_LIGNE];
    char reponse[TAILLE_REPONSE];
    int depassements = 0;
    const char *cause = "inconnue";

    /* Les signaux d'arrêt sont traités par le thread principal seulement. */
    sigset_t masque;
    sigemptyset(&masque);
    sigaddset(&masque, SIGINT);
    sigaddset(&masque, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &masque, NULL);

    journaliser("INFO", ctx, "CONNECT");

    if (poser_delais(ctx->fd) < 0) {
        journaliser("ERROR", ctx, "setsockopt(delais) errno=%d", errno);
        cause = "erreur setsockopt";
        goto fin;
    }

    if (repondre(ctx->fd, "HELLO %s v1\n", NOM_SERVICE) < 0) {  /* EX-05 */
        cause = "envoi banniere impossible";
        goto fin;
    }

    for (;;) {
        int ferme = 0;
        ssize_t n = lire_ligne(ctx->fd, &tl, ligne, sizeof ligne, &ferme);

        if (n == -2) {                                          /* EX-07 */
            depassements++;
            journaliser("WARN", ctx, "LINE_TOO_LONG (%d/%d)",
                        depassements, MAX_DEPASSEMENTS);
            if (repondre(ctx->fd, "ERR 413 LINE_TOO_LONG\n") < 0) {
                cause = "envoi impossible";
                goto fin;
            }
            if (depassements >= MAX_DEPASSEMENTS) {
                journaliser("WARN", ctx, "fermeture : %d lignes trop longues",
                            depassements);
                cause = "lignes trop longues";
                goto fin;
            }
            continue;
        }

        if (n == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {      /* EX-10 */
                journaliser("WARN", ctx, "TIMEOUT inactivite > %d s",
                            DELAI_INACTIVITE_S);
                repondre(ctx->fd, "ERR 408 TIMEOUT\n");  /* au mieux */
                cause = "timeout";
            } else {
                journaliser("WARN", ctx, "recv errno=%d", errno);
                cause = "erreur reseau";
            }
            goto fin;
        }

        if (ferme) {                                            /* recv == 0 */
            cause = "fermeture par le client";
            goto fin;
        }

        /* Octet nul dans la ligne : strlen() s'arrêterait avant la fin et
         * la commande serait mal comprise. On la rejette explicitement. */
        if (strlen(ligne) != (size_t)n) {
            journaliser("WARN", ctx, "PROTO ERR 400 BAD_CHAR (octet nul)");
            if (repondre(ctx->fd, "ERR 400 BAD_CHAR\n") < 0) {
                cause = "envoi impossible";
                goto fin;
            }
            continue;
        }

        action_t action = traiter_commande(ctx, ligne, reponse,
                                           sizeof reponse);
        if (envoyer_tout(ctx->fd, reponse, strlen(reponse)) < 0) {  /* EX-08 */
            /* EPIPE (32) ou ECONNRESET (104) : le client est parti. Grâce à
             * EX-09, c'est une erreur de retour et non un SIGPIPE mortel. */
            journaliser("WARN", ctx, "send errno=%d", errno);
            cause = "envoi impossible";
            goto fin;
        }
        if (action == ACTION_FERMER) {
            cause = "QUIT";
            goto fin;
        }
    }

fin:
    /* EX-12 : point de sortie UNIQUE. Chaque étape est faite une seule fois,
     * quel que soit le chemin qui a mené ici. */
    if (close(ctx->fd) < 0)
        journaliser("WARN", ctx, "close errno=%d", errno);
    journaliser("INFO", ctx, "DISCONNECT cause=%s", cause);

    struct in_addr ip = ctx->adr.sin_addr;   /* copie avant free()          */
    free(ctx);
    liberer_place(ip);                  /* décrément sous verrou_clients */
    return NULL;
}

/* ======================================================================== */
/* Thread principal                                                         */
/* ======================================================================== */

/* EX-02 : socket d'écoute IPv4. Retourne le descripteur ou -1. */
static int creer_socket_ecoute(unsigned short port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return -1;
    }

    int oui = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &oui, sizeof oui) < 0) {
        perror("setsockopt(SO_REUSEADDR)");
        close(fd);
        return -1;
    }

    struct sockaddr_in adr;
    memset(&adr, 0, sizeof adr);
    adr.sin_family = AF_INET;
    adr.sin_addr.s_addr = htonl(INADDR_ANY);
    adr.sin_port = htons(port);

    if (bind(fd, (struct sockaddr *)&adr, sizeof adr) < 0) {
        perror("bind");
        close(fd);
        return -1;
    }
    if (listen(fd, BACKLOG) < 0) {
        perror("listen");
        close(fd);
        return -1;
    }
    return fd;
}

static int installer_signaux(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);

    /* EX-09 : ignorer SIGPIPE pour tout le processus (en plus de
     * MSG_NOSIGNAL dans envoyer_tout). */
    sa.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &sa, NULL) < 0) {
        perror("sigaction(SIGPIPE)");
        return -1;
    }

    /* Bonus : arrêt propre. Pas de SA_RESTART : accept() est interrompu. */
    sa.sa_handler = sur_signal_arret;
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, NULL) < 0 || sigaction(SIGTERM, &sa, NULL) < 0) {
        perror("sigaction(SIGINT/SIGTERM)");
        return -1;
    }
    return 0;
}

/* Refus d'un client (EX-04) : BUSY, fermeture, journal. Aucun thread créé. */
static void refuser(const contexte_client_t *ctx, place_t raison)
{
    envoyer_tout(ctx->fd, "BUSY\n", 5);      /* au mieux : 5 octets, socket neuve */
    if (close(ctx->fd) < 0)
        perror("close");
    journaliser("WARN", ctx, "BUSY refuse (%s)",
                raison == PLACE_IP_PLEINE ? "limite par IP" : "serveur plein");
}

int main(int argc, char *argv[])
{
    long port = PORT_DEFAUT, max = MAX_CLIENTS_DEFAUT, par_ip = 0;

    /* ---- EX-01 : arguments ---------------------------------------------- */
    if (argc > 4
        || (argc > 1 && lire_entier(argv[1], PORT_MIN, PORT_MAX, &port) < 0)
        || (argc > 2 && lire_entier(argv[2], 1, MAX_CLIENTS_LIMITE, &max) < 0)
        || (argc > 3 && lire_entier(argv[3], 0, max, &par_ip) < 0)) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }
    max_clients = (unsigned)max;
    max_par_ip = (unsigned)par_ip;

    if (installer_signaux() < 0)
        return EXIT_FAILURE;

    if (journal_ouvrir(FICHIER_JOURNAL) < 0) {
        perror("fopen(" FICHIER_JOURNAL ")");
        return EXIT_FAILURE;
    }

    int srv = creer_socket_ecoute((unsigned short)port);
    if (srv < 0) {
        journal_fermer();
        return EXIT_FAILURE;
    }
    fd_ecoute_signal = srv;

    journaliser("INFO", NULL, "START port=%ld max_clients=%u max_par_ip=%u "
                "pid=%ld", port, max_clients, max_par_ip, (long)getpid());

    unsigned long prochain_id_session = 1;   /* utilisé par ce seul thread */

    /* ---- EX-03 : le thread principal ne fait que accept + contrôle ------ */
    while (!arret_demande) {
        contexte_client_t c;
        socklen_t lg = sizeof c.adr;

        c.fd = accept(srv, (struct sockaddr *)&c.adr, &lg);
        if (c.fd < 0) {
            if (arret_demande)
                break;                        /* réveillé par shutdown()    */
            if (errno == EINTR || errno == ECONNABORTED || errno == EPROTO)
                continue;                     /* erreurs passagères          */
            journaliser("ERROR", NULL, "accept errno=%d", errno);
            if (errno == EMFILE || errno == ENFILE || errno == ENOBUFS
                || errno == ENOMEM) {
                /* Plus de descripteurs : on patiente au lieu de boucler. */
                struct timespec pause = { .tv_sec = 0, .tv_nsec = 100000000 };
                nanosleep(&pause, NULL);
                continue;
            }
            break;                            /* erreur fatale de l'écoute   */
        }
        c.id_session = prochain_id_session++;

        /* ---- EX-04 : check-then-act atomique dans etat.c ---------------- */
        place_t place = reserver_place(max_clients, max_par_ip,
                                            c.adr.sin_addr);
        if (place != PLACE_OK) {
            refuser(&c, place);
            continue;
        }

        /* Contexte sur le tas (jamais &variable_locale) : libéré par le thread. */
        contexte_client_t *ctx = malloc(sizeof *ctx);
        if (ctx == NULL) {
            journaliser("ERROR", &c, "malloc contexte : session refusee");
            close(c.fd);
            liberer_place(c.adr.sin_addr);
            continue;
        }
        *ctx = c;

        pthread_t tid;
        int rc = pthread_create(&tid, NULL, gerer_client, ctx);
        if (rc != 0) {
            /* Le thread n'existe pas : c'est à nous de tout libérer. */
            journaliser("ERROR", &c, "pthread_create rc=%d : session refusee",
                        rc);
            envoyer_tout(c.fd, "BUSY\n", 5);
            close(c.fd);
            free(ctx);
            liberer_place(c.adr.sin_addr);
            continue;
        }
        rc = pthread_detach(tid);   /* ressources du thread libérées à sa fin */
        if (rc != 0)
            journaliser("ERROR", &c, "pthread_detach rc=%d", rc);
    }

    /* ---- Bonus : arrêt propre ------------------------------------------ */
    fd_ecoute_signal = -1;
    if (close(srv) < 0)
        perror("close(ecoute)");
    unsigned actifs = serveur_clients_actifs();
    journaliser("INFO", NULL, "SHUTDOWN : plus d'accept, attente de %u "
                "session(s)", actifs);
    unsigned restants = attendre_fin_sessions(DELAI_INACTIVITE_S + 5);
    if (restants > 0)
        journaliser("WARN", NULL, "SHUTDOWN : %u session(s) encore active(s), "
                    "arret force", restants);
    else
        journaliser("INFO", NULL, "STOP : toutes les sessions sont terminees");

    journal_fermer();
    return restants == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
