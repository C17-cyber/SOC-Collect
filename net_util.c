/*
 * net_util.c — Lecture par ligne, envoi complet et réponse formatée.
 *
 * Responsable : Marwan.
 * Exigences   : EX-06 (lecture par ligne), EX-07 (resynchronisation),
 *               EX-08 (écriture complète), EX-09 (SIGPIPE).
 *
 * Ces fonctions sont réentrantes : elles n'utilisent aucune variable
 * globale ni statique. Chaque thread passe son propre tampon_ligne_t.
 */
#include "net_util.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

/*
 * MSG_NOSIGNAL (Linux) : si le pair a fermé, send() renvoie -1/EPIPE au lieu
 * de lever SIGPIPE. Sur les systèmes qui ne l'ont pas (macOS), on retombe sur
 * signal(SIGPIPE, SIG_IGN) posé dans main() : les deux protections coexistent.
 */
#ifdef MSG_NOSIGNAL
#define DRAPEAUX_ENVOI MSG_NOSIGNAL
#else
#define DRAPEAUX_ENVOI 0
#endif

int envoyer_tout(int fd, const char *buf, size_t len)
{
    size_t envoye = 0;

    while (envoye < len) {
        ssize_t n = send(fd, buf + envoye, len - envoye, DRAPEAUX_ENVOI);
        if (n < 0) {
            if (errno == EINTR)
                continue;           /* interrompu par un signal : on reprend */
            return -1;              /* EPIPE, ECONNRESET, EAGAIN (délai)...  */
        }
        envoye += (size_t)n;        /* envoi partiel : on continue la boucle */
    }
    return 0;
}

int repondre(int fd, const char *fmt, ...)
{
    char tampon[TAILLE_REPONSE];
    va_list ap;

    va_start(ap, fmt);
    int n = vsnprintf(tampon, sizeof tampon, fmt, ap);
    va_end(ap);

    if (n < 0)
        return -1;                  /* erreur de formatage */
    if ((size_t)n >= sizeof tampon) {
        errno = EMSGSIZE;           /* troncature : on n'envoie rien de faux */
        return -1;
    }
    return envoyer_tout(fd, tampon, (size_t)n);
}

/*
 * Extrait de tl la ligne qui se termine en position idx_nl ('\n'),
 * la copie dans ligne (sans '\r' final) et décale les octets restants.
 * Retourne la longueur copiée, ou -2 si la ligne ne tient pas dans ligne.
 */
static ssize_t extraire_ligne(tampon_ligne_t *tl, size_t idx_nl,
                              char *ligne, size_t taille)
{
    size_t lg = idx_nl;                         /* octets avant le '\n'     */
    if (lg > 0 && tl->buf[lg - 1] == '\r')      /* tolérance nc -C / telnet */
        lg--;

    ssize_t ret;
    if (lg + 1 > taille) {                      /* +1 pour le '\0'          */
        ret = -2;
    } else {
        memcpy(ligne, tl->buf, lg);
        ligne[lg] = '\0';
        ret = (ssize_t)lg;
    }

    /* On consomme la ligne et son '\n', on garde ce qui suit. */
    size_t reste = tl->len - (idx_nl + 1);
    memmove(tl->buf, tl->buf + idx_nl + 1, reste);
    tl->len = reste;
    return ret;
}

ssize_t lire_ligne(int fd, tampon_ligne_t *tl,
                   char *ligne, size_t taille, int *ferme)
{
    *ferme = 0;
    if (taille == 0) {
        errno = EINVAL;
        return -1;
    }

    for (;;) {
        /* 1) Une ligne complète est-elle déjà dans le tampon ? */
        char *nl = memchr(tl->buf, '\n', tl->len);
        if (nl != NULL)
            return extraire_ligne(tl, (size_t)(nl - tl->buf), ligne, taille);

        /* 2) Tampon plein sans '\n' : la ligne fait au moins MAX_LIGNE
         *    octets sans son '\n', donc elle dépasse la limite. On jette tout
         *    jusqu'au prochain '\n' (resynchronisation) avant de signaler -2.
         *    Mémoire bornée : on réutilise tl->buf, quelle que soit la taille
         *    de la ligne (1 000 ou 100 000 octets). */
        if (tl->len == sizeof tl->buf) {
            for (;;) {
                ssize_t n = recv(fd, tl->buf, sizeof tl->buf, 0);
                if (n < 0) {
                    if (errno == EINTR)
                        continue;
                    tl->len = 0;
                    return -1;
                }
                if (n == 0) {           /* fermeture au milieu de la ligne */
                    tl->len = 0;
                    *ferme = 1;
                    return 0;
                }
                char *fin = memchr(tl->buf, '\n', (size_t)n);
                if (fin != NULL) {      /* on garde les octets après '\n'  */
                    size_t reste = (size_t)n - (size_t)(fin - tl->buf) - 1;
                    memmove(tl->buf, fin + 1, reste);
                    tl->len = reste;
                    return -2;
                }
                /* pas de '\n' : ces n octets sont jetés, on continue */
            }
        }

        /* 3) Lecture bornée : jamais plus que la place libre du tampon. */
        ssize_t n = recv(fd, tl->buf + tl->len, sizeof tl->buf - tl->len, 0);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0) {                   /* le pair a fermé proprement       */
            *ferme = 1;                 /* un reste sans '\n' est abandonné */
            return 0;
        }
        tl->len += (size_t)n;
    }
}
