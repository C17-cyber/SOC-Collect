# =============================================================================
#  SOC-Collect — Makefile
#  Responsable : Marwan
#
#  Options imposées par le sujet : gcc -Wall -Wextra -Werror -g -pthread
#  Chaque variante (normale, TSan, ASan) compile ses objets dans son propre
#  dossier : on ne mélange jamais des .o compilés avec des options
#  incompatibles, et TSan n'est jamais combiné avec ASan.
# =============================================================================

# bash + pipefail : dans « scenario.sh | tee », un échec du scénario doit
# faire échouer make (et donc la CI), pas être masqué par le succès de tee.
SHELL       := /bin/bash
.SHELLFLAGS := -o pipefail -c

CC      := gcc
CFLAGS  := -Wall -Wextra -Werror -g -pthread
DEPFLAGS = -MMD -MP          # dépendances .h générées automatiquement
LDFLAGS := -pthread

TSAN_FLAGS := -fsanitize=thread -O1 -fno-omit-frame-pointer
ASAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer

SRC_SERVEUR := serveur.c net_util.c protocole.c etat.c journal.c
SRC_CLIENT  := client.c net_util.c
SRC_UNIT    := tests/test_protocole.c protocole.c etat.c journal.c

OBJ_SERVEUR      := $(SRC_SERVEUR:%.c=build/%.o)
OBJ_CLIENT       := $(SRC_CLIENT:%.c=build/%.o)
OBJ_UNIT         := $(SRC_UNIT:%.c=build/%.o)
OBJ_SERVEUR_TSAN := $(SRC_SERVEUR:%.c=build/tsan/%.o)
OBJ_SERVEUR_ASAN := $(SRC_SERVEUR:%.c=build/asan/%.o)

.PHONY: all clean tsan asan test test-rapide test-tsan unit valgrind \
        capacite sigpipe help

## all        : compile ./serveur et ./client (cible par défaut)
all: serveur client

serveur: $(OBJ_SERVEUR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

client: $(OBJ_CLIENT)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

## tsan       : compile ./serveur_tsan avec ThreadSanitizer (-fsanitize=thread)
tsan: serveur_tsan

serveur_tsan: $(OBJ_SERVEUR_TSAN)
	$(CC) $(CFLAGS) $(TSAN_FLAGS) -o $@ $^ $(LDFLAGS)

build/tsan/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(TSAN_FLAGS) $(DEPFLAGS) -c $< -o $@

## asan       : compile ./serveur_asan avec AddressSanitizer + UBSan
asan: serveur_asan

serveur_asan: $(OBJ_SERVEUR_ASAN)
	$(CC) $(CFLAGS) $(ASAN_FLAGS) -o $@ $^ $(LDFLAGS)

build/asan/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(ASAN_FLAGS) $(DEPFLAGS) -c $< -o $@

## unit       : tests unitaires du protocole, sans réseau
unit: build/test_protocole
	./build/test_protocole

build/test_protocole: $(OBJ_UNIT)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

## test       : recette complète T1..T10 (+ tests complémentaires) -> tests/resultats.txt
test: all unit
	bash tests/scenario.sh 2>&1 | tee tests/resultats.txt

## test-rapide: recette sans le test d'inactivité de 60 s (T8 en SKIP)
test-rapide: all
	bash tests/scenario.sh --rapide

## test-tsan  : recette rapide sur ./serveur_tsan -> tests/tsan.txt
test-tsan: tsan client
	bash tests/tsan.sh 2>&1 | tee tests/tsan.txt

## valgrind   : test T10 seul (20 connexions sous Valgrind) -> tests/valgrind.txt
valgrind: all
	bash tests/scenario.sh --seulement T10

## capacite   : mesures de capacité 4 / 50 / 200 clients -> tests/capacite.txt
capacite: all
	bash tests/capacite.sh 2>&1 | tee tests/capacite.txt

## sigpipe    : contre-expérience EX-09 (serveur sans protection) -> tests/sigpipe.txt
sigpipe: all
	bash tests/contre_experience_sigpipe.sh 2>&1 | tee tests/sigpipe.txt

## clean      : supprime binaires et objets
clean:
	rm -rf build serveur client serveur_tsan serveur_asan

## help       : affiche cette aide
help:
	@grep -E '^## ' Makefile | sed 's/^## /  make /'

-include $(OBJ_SERVEUR:.o=.d) $(OBJ_CLIENT:.o=.d) $(OBJ_UNIT:.o=.d) \
         $(OBJ_SERVEUR_TSAN:.o=.d) $(OBJ_SERVEUR_ASAN:.o=.d)
