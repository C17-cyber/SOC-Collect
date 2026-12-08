/*
 * client.c — Client interactif SOC-Collect (EX-16) avec mode fragmenté (EX-17).
 *
 * Responsable : Joseph.
 *
 * Usage : ./client <ip> <port> [-frag <n>]
 *
 * Fonctionnement : poll() surveille à la fois le clavier (stdin) et la
 * socket. Chaque ligne lue sur stdin est envoyée avec envoyer_tout() (en
 * morceaux de n octets espacés de 100 ms en mode -frag) ; tout ce que le
 * serveur envoie est affiché dès réception. Cela gère naturellement les
 * réponses multi-lignes (LAST ... END), BUSY, ERR 408 TIMEOUT et BYE.
 * En fin de stdin (Ctrl+D ou fichier), le client ferme son sens d'écriture
 * (shutdown SHUT_WR) et affiche les dernières réponses jusqu'à la fermeture
 * par le serveur.
 *
 * Codes de sortie : 0 fin normale, 1 erreur d'usage/réseau, 2 serveur BUSY.
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "commun.h"
#include "net_util.h"

#define TAILLE_ENTREE  8192          /* tampon clavier (lignes longues OK)  */
#define PAUSE_FRAG_NS  100000000L    /* 100 ms entre deux fragments (EX-17) */

static void usage(const char *prog)
{
    fprintf(stderr, "Usage : %s <ip> <port> [-frag <n>]\n"
                    "  -frag <n> : envoie chaque ligne par morceaux de n "
                    "octets (1..%d), 100 ms entre deux morceaux\n",
            prog, TAILLE_ENTREE);
}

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

/* Envoie une ligne entière, ou par fragments de taille_frag octets. */
static int envoyer_ligne(int fd, const char *ligne, size_t lg, size_t taille_frag)
{
    if (taille_frag == 0)
        return envoyer_tout(fd, ligne, lg);

    for (size_t pos = 0; pos < lg; pos += taille_frag) {
        size_t morceau = lg - pos < taille_frag ? lg - pos : taille_frag;
        if (envoyer_tout(fd, ligne + pos, morceau) < 0)
            return -1;
        if (pos + morceau < lg) {
            struct timespec pause = { .tv_sec = 0, .tv_nsec = PAUSE_FRAG_NS };
            while (nanosleep(&pause, &pause) < 0 && errno == EINTR)
                ;                     /* reprend la pause restante */
        }
    }
    return 0;
}

/*
 * Lit ce que le serveur a envoyé et l'affiche. Retourne 0 si la connexion
 * reste ouverte, 1 si le serveur a fermé, -1 en cas d'erreur.
 * *busy passe à 1 si la toute première réponse est "BUSY".
 */
static int afficher_reception(int fd, int *premiere, int *busy)
{
    char buf[1024];
    ssize_t n = recv(fd, buf, sizeof buf, 0);
    if (n < 0)
        return errno == EINTR ? 0 : -1;
    if (n == 0)
        return 1;

    if (*premiere) {
        *premiere = 0;
        if (n >= 4 && memcmp(buf, "BUSY", 4) == 0)
            *busy = 1;
    }
    if (fwrite(buf, 1, (size_t)n, stdout) != (size_t)n)
        return -1;
    fflush(stdout);
    return 0;
}

int main(int argc, char *argv[])
{
    long port = 0, frag = 0;

    if (argc != 3 && argc != 5) {
        usage(argv[0]);
        return 1;
    }
    if (lire_entier(argv[2], 1, 65535, &port) < 0) {
        fprintf(stderr, "Port invalide : %s\n", argv[2]);
        usage(argv[0]);
        return 1;
    }
    if (argc == 5 && (strcmp(argv[3], "-frag") != 0
                      || lire_entier(argv[4], 1, TAILLE_ENTREE, &frag) < 0)) {
        usage(argv[0]);
        return 1;
    }

    struct sockaddr_in adr;
    memset(&adr, 0, sizeof adr);
    adr.sin_family = AF_INET;
    adr.sin_port = htons((unsigned short)port);
    if (inet_pton(AF_INET, argv[1], &adr.sin_addr) != 1) {
        fprintf(stderr, "Adresse IPv4 invalide : %s\n", argv[1]);
        return 1;
    }

    /* Écrire vers un serveur qui a fermé ne doit pas tuer le client. */
    signal(SIGPIPE, SIG_IGN);

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return 1;
    }
    if (connect(fd, (struct sockaddr *)&adr, sizeof adr) < 0) {
        perror("connect");
        close(fd);
        return 1;
    }

    char entree[TAILLE_ENTREE];
    size_t lg_entree = 0;
    int stdin_ouvert = 1, premiere = 1, busy = 0, code = 0;

    for (;;) {
        struct pollfd pfd[2] = {
            { .fd = fd,           .events = POLLIN },
            { .fd = STDIN_FILENO, .events = POLLIN },
        };
        int nb = poll(pfd, stdin_ouvert ? 2 : 1, -1);
        if (nb < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
            code = 1;
            break;
        }

        /* --- Données du serveur : affichage immédiat --- */
        if (pfd[0].revents & (POLLIN | POLLHUP | POLLERR)) {
            int r = afficher_reception(fd, &premiere, &busy);
            if (r != 0) {
                if (r < 0) {
                    perror("recv");
                    code = 1;
                } else if (busy) {
                    fprintf(stderr, "[client] serveur plein (BUSY)\n");
                    code = 2;
                } else {
                    fprintf(stderr, "[client] connexion fermee par le serveur\n");
                }
                break;
            }
        }

        /* --- Clavier : on accumule, on envoie ligne par ligne --- */
        if (stdin_ouvert && (pfd[1].revents & (POLLIN | POLLHUP | POLLERR))) {
            ssize_t n = read(STDIN_FILENO, entree + lg_entree,
                             sizeof entree - lg_entree);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0) {
                /* Fin de stdin : on envoie le reste éventuel, puis on
                 * signale au serveur qu'on n'écrira plus. */
                if (lg_entree > 0
                    && envoyer_ligne(fd, entree, lg_entree, (size_t)frag) < 0) {
                    perror("send");
                    code = 1;
                    break;
                }
                lg_entree = 0;
                stdin_ouvert = 0;
                shutdown(fd, SHUT_WR);
                continue;
            }
            lg_entree += (size_t)n;

            /* Envoyer chaque ligne complète. */
            char *debut = entree, *nl;
            while ((nl = memchr(debut, '\n', lg_entree - (size_t)(debut - entree)))
                   != NULL) {
                size_t lg = (size_t)(nl - debut) + 1;      /* '\n' compris */
                if (envoyer_ligne(fd, debut, lg, (size_t)frag) < 0) {
                    perror("send");
                    code = 1;
                    goto fin;
                }
                debut = nl + 1;
            }
            lg_entree -= (size_t)(debut - entree);
            memmove(entree, debut, lg_entree);

            /* Ligne plus grande que le tampon : on l'envoie telle quelle
             * (le serveur répondra ERR 413, c'est voulu pour les tests). */
            if (lg_entree == sizeof entree) {
                if (envoyer_ligne(fd, entree, lg_entree, (size_t)frag) < 0) {
                    perror("send");
                    code = 1;
                    goto fin;
                }
                lg_entree = 0;
            }
        }
    }

fin:
    if (close(fd) < 0)
        perror("close");
    return code;
}
