/*
 * net_util.h — Tout ce qui touche au flux TCP (EX-06, EX-08, EX-09).
 *
 * Responsable : Marwan.
 *
 * Rappel fondamental : TCP est un FLUX d'octets, pas une suite de messages.
 * Un send() de 10 octets peut arriver en 3 recv(), et 3 send() peuvent
 * arriver en un seul recv(). Ces fonctions masquent cette réalité au reste
 * du programme.
 */
#ifndef NET_UTIL_H
#define NET_UTIL_H

#include <stddef.h>
#include <sys/types.h>
#include "commun.h"

/* Octets reçus mais pas encore consommés (structure imposée par EX-06). */
typedef struct {
    char   buf[MAX_LIGNE];  /* octets reçus, pas encore consommés */
    size_t len;             /* nombre d'octets valides dans buf   */
} tampon_ligne_t;

/*
 * Envoie exactement len octets de buf, en bouclant sur les send() partiels
 * et en reprenant sur EINTR. Utilise MSG_NOSIGNAL quand il existe (EX-09).
 * Retour : 0 si tout a été envoyé, -1 sinon (errno positionné).
 */
int envoyer_tout(int fd, const char *buf, size_t len);

/*
 * Formate une réponse (comme printf) dans un tampon borné de TAILLE_REPONSE
 * octets avec vsnprintf, refuse toute troncature, puis l'envoie avec
 * envoyer_tout(). Retour : 0 si OK, -1 si erreur de format, troncature
 * (errno = EMSGSIZE) ou erreur d'envoi.
 */
int repondre(int fd, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/*
 * Copie la prochaine ligne complète (sans '\n' ni '\r' final) dans ligne.
 * Retour :  longueur >= 0      ligne lue
 *           0 + *ferme = 1     le client a fermé (recv == 0)
 *           -1                 erreur (errno positionné ; EAGAIN/EWOULDBLOCK
 *                              signifie que le délai SO_RCVTIMEO a expiré)
 *           -2                 ligne plus longue que MAX_LIGNE - 1 : les octets
 *                              ont été jetés jusqu'au prochain '\n'
 *                              (resynchronisation, EX-07)
 * La ligne copiée est toujours terminée par '\0'. Elle peut contenir un
 * octet nul envoyé par le client : l'appelant compare strlen() et le retour.
 */
ssize_t lire_ligne(int fd, tampon_ligne_t *tl,
                   char *ligne, size_t taille, int *ferme);

#endif /* NET_UTIL_H */
