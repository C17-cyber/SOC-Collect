/*
 * client.c — Client C minimal de SOC-Collect (EX-16, EX-17).
 *
 * Usage : ./client <ip> <port> [-frag <n>]
 *   - connexion TCP à <ip>:<port> (IPv4), affichage de la bannière ;
 *   - boucle : ligne lue sur stdin -> envoyer_tout() -> affichage de la
 *     réponse du serveur ;
 *   - -frag <n> (EX-17) : chaque ligne est envoyée par morceaux de n octets,
 *     avec une pause de 100 ms entre deux morceaux (preuve que le serveur
 *     reconstitue les lignes, EX-06).
 *
 * Conception : poll() surveille à la fois stdin et la socket. Le client
 * affiche donc tout ce que le serveur envoie, quand il l'envoie : une
 * réponse sur une ligne, une réponse sur plusieurs lignes (LAST <k> ... END),
 * BUSY suivi de la fermeture, ERR 408 TIMEOUT, ou une fermeture spontanée.
 * À la fin de stdin, le client ferme son sens d'écriture (shutdown SHUT_WR),
 * attend les dernières réponses, puis s'arrête quand le serveur ferme.
 *
 * Codes de sortie : 0 fin normale, 1 erreur (arguments, connexion, réseau),
 * 3 serveur plein (BUSY).
 *
 * SIGPIPE : envoyer_tout() utilise MSG_NOSIGNAL (net_util.c) ; un serveur
 * qui ferme pendant un envoi donne une erreur EPIPE, jamais un arrêt brutal.
 */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "commun.h"
#include "net_util.h"

#define TAILLE_ENTREE   4096          /* tampon de lecture de stdin       */
#define PAUSE_FRAG_NS   100000000L    /* 100 ms entre deux morceaux       */
#define CODE_BUSY       3

static void usage(const char *prog)
{
    fprintf(stderr, "Usage : %s <ip> <port> [-frag <n>]\n"
                    "  ip   : adresse IPv4 du serveur (ex. 127.0.0.1)\n"
                    "  port : %d a %d\n"
                    "  -frag <n> : envoie chaque ligne par morceaux de n octets"
                    " (1 a %d), 100 ms entre deux\n",
            prog, PORT_MIN, PORT_MAX, TAILLE_ENTREE);
}

/* Conversion contrôlée (pas d'atoi) : tout l'argument doit être un entier
 * décimal dans [min, max]. Retour 0 si OK, -1 sinon. */
static int lire_entier(const char *s, long min, long max, long *res)
{
    char *fin = NULL;
    errno = 0;
    long v = strtol(s, &fin, 10);
    if (errno != 0 || fin == s || *fin != '\0' || v < min || v > max)
        return -1;
    *res = v;
    return 0;
}

/* Pause de 100 ms, reprise sur EINTR avec le temps restant. */
static void pause_fragment(void)
{
    struct timespec t = { 0, PAUSE_FRAG_NS };
    while (nanosleep(&t, &t) < 0 && errno == EINTR)
        ;
}

/* Envoie len octets, d'un bloc ou par morceaux de frag octets (EX-17). */
static int envoyer(int fd, const char *buf, size_t len, size_t frag)
{
    if (frag == 0)
        return envoyer_tout(fd, buf, len);
    for (size_t off = 0; off < len; off += frag) {
        size_t n = len - off < frag ? len - off : frag;
        if (off > 0)
            pause_fragment();
        if (envoyer_tout(fd, buf + off, n) < 0)
            return -1;
    }
    return 0;
}

/* Écrit tout sur stdout (affichage des réponses). */
static int afficher(const char *buf, size_t len)
{
    if (fwrite(buf, 1, len, stdout) != len)
        return -1;
    return fflush(stdout) == EOF ? -1 : 0;
}

/* Reconnaît la réponse BUSY (première ligne reçue = « BUSY »). */
static int est_busy(const char *debut, size_t len)
{
    return (len >= 5 && memcmp(debut, "BUSY\n", 5) == 0) ||
           (len >= 6 && memcmp(debut, "BUSY\r\n", 6) == 0);
}

int main(int argc, char *argv[])
{
    long port = 0, frag = 0;
    struct sockaddr_in adr;
    int code = 1;
    int fd = -1;

    /* ---- Arguments ------------------------------------------------------ */
    if (argc != 3 && argc != 5) {
        usage(argv[0]);
        return 1;
    }
    memset(&adr, 0, sizeof adr);
    adr.sin_family = AF_INET;
    if (inet_pton(AF_INET, argv[1], &adr.sin_addr) != 1) {
        fprintf(stderr, "Adresse IPv4 invalide : %s\n", argv[1]);
        usage(argv[0]);
        return 1;
    }
    if (lire_entier(argv[2], PORT_MIN, PORT_MAX, &port) < 0) {
        fprintf(stderr, "Port invalide : %s\n", argv[2]);
        usage(argv[0]);
        return 1;
    }
    adr.sin_port = htons((uint16_t)port);
    if (argc == 5) {
        if (strcmp(argv[3], "-frag") != 0 ||
            lire_entier(argv[4], 1, TAILLE_ENTREE, &frag) < 0) {
            fprintf(stderr, "Option invalide : %s %s\n", argv[3], argv[4]);
            usage(argv[0]);
            return 1;
        }
    }

    /* ---- Connexion ------------------------------------------------------ */
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return 1;
    }
    if (connect(fd, (struct sockaddr *)&adr, sizeof adr) < 0) {
        perror("connect");
        goto fin;
    }

    /* ---- Boucle : stdin -> serveur, serveur -> stdout --------------------- */
    char entree[TAILLE_ENTREE];       /* octets de stdin pas encore envoyés */
    size_t lg_entree = 0;
    char recu[TAILLE_REPONSE];
    int stdin_ouvert = 1;
    int premier_recu = 1;             /* le premier octet reçu : bannière/BUSY */

    for (;;) {
        struct pollfd pf[2] = {
            { .fd = fd, .events = POLLIN, .revents = 0 },
            { .fd = STDIN_FILENO, .events = POLLIN, .revents = 0 },
        };
        nfds_t nb = stdin_ouvert ? 2 : 1;

        if (poll(pf, nb, -1) < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
            goto fin;
        }

        /* Données du serveur : affichées telles quelles. */
        if (pf[0].revents & (POLLIN | POLLHUP | POLLERR)) {
            ssize_t n = recv(fd, recu, sizeof recu, 0);
            if (n < 0) {
                if (errno == EINTR)
                    continue;
                perror("recv");
                goto fin;
            }
            if (n == 0) {                       /* fermeture par le serveur */
                code = 0;
                goto fin;
            }
            if (premier_recu && est_busy(recu, (size_t)n)) {
                afficher(recu, (size_t)n);
                fprintf(stderr, "Serveur plein (BUSY) : reessayer plus tard.\n");
                code = CODE_BUSY;
                goto fin;
            }
            premier_recu = 0;
            if (afficher(recu, (size_t)n) < 0) {
                perror("stdout");
                goto fin;
            }
        }

        /* Saisie : chaque ligne complète part au serveur. */
        if (stdin_ouvert && (pf[1].revents & (POLLIN | POLLHUP | POLLERR))) {
            ssize_t n = read(STDIN_FILENO, entree + lg_entree,
                             sizeof entree - lg_entree);
            if (n < 0) {
                if (errno == EINTR)
                    continue;
                perror("read stdin");
                goto fin;
            }
            if (n == 0) {
                /* Fin de stdin : dernier morceau sans '\n' envoyé tel quel,
                 * puis demi-fermeture ; on continue de lire les réponses. */
                if (lg_entree > 0 &&
                    envoyer(fd, entree, lg_entree, (size_t)frag) < 0) {
                    perror("envoi");
                    goto fin;
                }
                lg_entree = 0;
                stdin_ouvert = 0;
                if (shutdown(fd, SHUT_WR) < 0) {
                    perror("shutdown");
                    goto fin;
                }
                continue;
            }
            lg_entree += (size_t)n;

            /* Envoie chaque ligne terminée par '\n'. */
            size_t debut = 0;
            for (size_t i = 0; i < lg_entree; i++) {
                if (entree[i] != '\n')
                    continue;
                if (envoyer(fd, entree + debut, i + 1 - debut, (size_t)frag) < 0) {
                    perror("envoi");
                    goto fin;
                }
                debut = i + 1;
            }
            /* Tampon plein sans '\n' : ligne plus longue que le tampon, on
             * envoie ce qu'on a (le serveur répondra ERR 413). */
            if (debut == 0 && lg_entree == sizeof entree) {
                if (envoyer(fd, entree, lg_entree, (size_t)frag) < 0) {
                    perror("envoi");
                    goto fin;
                }
                debut = lg_entree;
            }
            memmove(entree, entree + debut, lg_entree - debut);
            lg_entree -= debut;
        }
    }

fin:
    if (fd >= 0 && close(fd) < 0)
        perror("close");
    return code;
}
