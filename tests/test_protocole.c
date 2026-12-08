/*
 * tests/test_protocole.c — Tests unitaires de traiter_commande(), sans socket.
 *
 * Responsable : Samy (protocole) — relecture Joseph (QA).
 * Lancement   : make unit
 *
 * Illustre le contrat d'interface du sujet (partie 5) : la partie métier se
 * teste avec un simple main, pendant que la partie réseau est construite.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>

#include "../commun.h"
#include "../etat.h"
#include "../journal.h"
#include "../protocole.h"

static int nb_tests = 0, nb_echecs = 0;

/* Vérifie que la réponse à `ligne` vaut exactement `attendu`. */
static void verifier(const char *ligne, const char *attendu,
                     action_t action_attendue)
{
    contexte_client_t ctx = { .fd = -1, .id_session = 99 };
    ctx.adr.sin_family = AF_INET;
    ctx.adr.sin_port = htons(40000);
    inet_pton(AF_INET, "127.0.0.1", &ctx.adr.sin_addr);

    char reponse[TAILLE_REPONSE];
    action_t a = traiter_commande(&ctx, ligne, reponse, sizeof reponse);

    nb_tests++;
    if (strcmp(reponse, attendu) != 0 || a != action_attendue) {
        nb_echecs++;
        printf("  [FAIL] \"%s\"\n         attendu : %s         obtenu  : %s",
               ligne, attendu, reponse);
    } else {
        printf("  [PASS] %-45.45s -> %s", ligne[0] ? ligne : "(ligne vide)",
               reponse);
    }
}

/* Vérifie qu'une réponse commence par un préfixe (contenu variable). */
static void verifier_contient(const char *ligne, const char *extrait)
{
    char reponse[TAILLE_REPONSE];
    traiter_commande(NULL, ligne, reponse, sizeof reponse);
    nb_tests++;
    if (strstr(reponse, extrait) == NULL) {
        nb_echecs++;
        printf("  [FAIL] \"%s\" ne contient pas \"%s\" :\n%s", ligne, extrait,
               reponse);
    } else {
        printf("  [PASS] %-45.45s contient \"%s\"\n", ligne, extrait);
    }
}

static void verifier_neutralisation(const char *src, const char *attendu)
{
    char dst[256];
    journal_neutraliser(dst, sizeof dst, src);
    nb_tests++;
    if (strcmp(dst, attendu) != 0) {
        nb_echecs++;
        printf("  [FAIL] neutraliser -> \"%s\" (attendu \"%s\")\n", dst, attendu);
    } else {
        printf("  [PASS] neutraliser -> \"%s\"\n", dst);
    }
}

int main(void)
{
    /* Le journal écrit sur stderr : on le détourne pour garder une sortie
     * lisible. Les erreurs de test sont affichées sur stdout. */
    if (freopen("build/test_protocole.stderr", "w", stderr) == NULL)
        perror("freopen");

    printf("== ALERT ==\n");
    verifier("ALERT INFO ids-01 Scan de ports", "OK 1\n", ACTION_CONTINUER);
    verifier("ALERT WARN fw_02 Regle 12 declenchee", "OK 2\n", ACTION_CONTINUER);
    verifier("ALERT CRIT av-3 Malware detecte", "OK 3\n", ACTION_CONTINUER);
    verifier("ALERT DEBUG ids-01 x", "ERR 400 BAD_LEVEL\n", ACTION_CONTINUER);
    verifier("ALERT info ids-01 x", "ERR 400 BAD_LEVEL\n", ACTION_CONTINUER);
    verifier("ALERT", "ERR 400 MISSING_ARG\n", ACTION_CONTINUER);
    verifier("ALERT INFO", "ERR 400 MISSING_ARG\n", ACTION_CONTINUER);
    verifier("ALERT INFO ids-01", "ERR 400 MISSING_ARG\n", ACTION_CONTINUER);
    verifier("ALERT INFO ids-01 ", "ERR 400 MISSING_ARG\n", ACTION_CONTINUER);
    verifier("ALERT  INFO ids-01 x", "ERR 400 MISSING_ARG\n", ACTION_CONTINUER);
    verifier("ALERT INFO ids.01 x", "ERR 400 BAD_SOURCE\n", ACTION_CONTINUER);
    verifier("ALERT INFO abcdefghijklmnopqrstuvwxyz0123456 x",   /* 33 car. */
             "ERR 400 BAD_SOURCE\n", ACTION_CONTINUER);
    verifier("ALERT INFO abcdefghijklmnopqrstuvwxyz012345 x",    /* 32 car. */
             "OK 4\n", ACTION_CONTINUER);
    verifier("ALERT CRIT s  message   avec   espaces ", "OK 5\n",
             ACTION_CONTINUER);

    printf("== STATS / QUIT / inconnues ==\n");
    verifier("STATS", "STATS total=5 info=2 warn=1 crit=2 actifs=0\n",
             ACTION_CONTINUER);
    verifier("STATS maintenant", "ERR 400 TOO_MANY_ARGS\n", ACTION_CONTINUER);
    verifier("QUIT", "BYE\n", ACTION_FERMER);
    verifier("QUIT 1", "ERR 400 TOO_MANY_ARGS\n", ACTION_CONTINUER);
    verifier("FOO", "ERR 400 UNKNOWN_CMD\n", ACTION_CONTINUER);
    verifier("stats", "ERR 400 UNKNOWN_CMD\n", ACTION_CONTINUER);
    verifier("ALERTX INFO a b", "ERR 400 UNKNOWN_CMD\n", ACTION_CONTINUER);
    verifier("", "ERR 400 UNKNOWN_CMD\n", ACTION_CONTINUER);

    printf("== LAST (bonus) ==\n");
    verifier("LAST", "ERR 400 MISSING_ARG\n", ACTION_CONTINUER);
    verifier("LAST 0", "ERR 400 BAD_ARG\n", ACTION_CONTINUER);
    verifier("LAST 11", "ERR 400 BAD_ARG\n", ACTION_CONTINUER);
    verifier("LAST -1", "ERR 400 BAD_ARG\n", ACTION_CONTINUER);
    verifier("LAST abc", "ERR 400 BAD_ARG\n", ACTION_CONTINUER);
    verifier("LAST 3x", "ERR 400 BAD_ARG\n", ACTION_CONTINUER);
    verifier("LAST 99999999999999999999999", "ERR 400 BAD_ARG\n",
             ACTION_CONTINUER);
    verifier("LAST 2 3", "ERR 400 TOO_MANY_ARGS\n", ACTION_CONTINUER);
    /* Format : #<id> <date> <NIVEAU> <source> <ip:port> <message>, espaces
     * du message conservés (ici il commence par un espace). */
    verifier_contient("LAST 1",
                      " CRIT s 127.0.0.1:40000  message   avec   espaces \nEND\n");
    verifier_contient("LAST 2", "#4 ");

    /* Remplit le tampon circulaire au-delà de sa capacité. */
    char reponse[TAILLE_REPONSE];
    for (int i = 0; i < 12; i++)
        traiter_commande(NULL, "ALERT INFO remplissage x", reponse,
                         sizeof reponse);
    verifier_contient("LAST 10", "#8 ");      /* plus ancienne conservée */
    verifier_contient("LAST 10", "#17 ");     /* plus récente            */
    traiter_commande(NULL, "LAST 10", reponse, sizeof reponse);
    nb_tests++;
    if (strstr(reponse, "#7 ") != NULL) {
        nb_echecs++;
        printf("  [FAIL] #7 aurait du etre ecrasee\n");
    } else {
        printf("  [PASS] tampon circulaire : #7 ecrasee, 10 conservees\n");
    }

    printf("== Neutralisation du journal ==\n");
    verifier_neutralisation("texte normal", "texte normal");
    verifier_neutralisation("a\nfaux [CRIT]", "a\\x0afaux [CRIT]");
    verifier_neutralisation("cr\r esc\x1b[31m", "cr\\x0d esc\\x1b[31m");
    verifier_neutralisation("anti\\slash", "anti\\x5cslash");

    printf("\nTests unitaires : %d, reussis : %d, echecs : %d\n",
           nb_tests, nb_tests - nb_echecs, nb_echecs);
    return nb_echecs == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
