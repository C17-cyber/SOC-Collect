# =============================================================================
#  SOC-Collect — Makefile
#  Responsable : Marwan
#
#  Options imposées par le sujet : gcc -Wall -Wextra -Werror -g -pthread
#
#  DÉVELOPPEMENT PROGRESSIF : pour chaque module de l'équipe, le Makefile
#  compile le fichier réel s'il existe à la racine, sinon le stub temporaire
#  de stubs/. Ajouter protocole.c + etat.c (Samy) ou journal.c (Joseph)
#  suffit : aucune modification du Makefile n'est nécessaire.
#    make           -> socle, avec les stubs des modules absents
#    make complet   -> exige TOUS les modules réels (échoue sinon)
#  Chaque variante (normale, TSan, ASan) compile dans son propre dossier.
# =============================================================================

# bash + pipefail : dans « script | tee », un échec doit faire échouer make.
SHELL       := /bin/bash
.SHELLFLAGS := -o pipefail -c

CC      := gcc
CFLAGS  := -Wall -Wextra -Werror -g -pthread -I.
DEPFLAGS = -MMD -MP          # dépendances .h générées automatiquement
LDFLAGS := -pthread

TSAN_FLAGS := -fsanitize=thread -O1 -fno-omit-frame-pointer
ASAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer

# ---- Choix réel / stub ------------------------------------------------------
# Samy : protocole.c et etat.c vont ensemble (protocole.c utilise etat.c).
ifneq ($(wildcard protocole.c),)
  SRC_METIER := protocole.c $(wildcard etat.c)
else
  SRC_METIER := stubs/protocole_stub.c
endif
# Joseph : journal.c
ifneq ($(wildcard journal.c),)
  SRC_JOURNAL := journal.c
else
  SRC_JOURNAL := stubs/journal_stub.c
endif
MODULES_REELS := protocole.c etat.c journal.c client.c
MODULES_ABSENTS := $(filter-out $(wildcard $(MODULES_REELS)),$(MODULES_REELS))

SRC_SERVEUR := serveur.c net_util.c $(SRC_METIER) $(SRC_JOURNAL)
SRC_CLIENT  := client.c net_util.c

OBJ_SERVEUR      := $(SRC_SERVEUR:%.c=build/%.o)
OBJ_CLIENT       := $(SRC_CLIENT:%.c=build/%.o)
OBJ_SERVEUR_TSAN := $(SRC_SERVEUR:%.c=build/tsan/%.o)
OBJ_SERVEUR_ASAN := $(SRC_SERVEUR:%.c=build/asan/%.o)

# Le client (Joseph) n'est compilé que lorsqu'il existe.
CIBLES_ALL := serveur $(if $(wildcard client.c),client)

.PHONY: all complet etat-modules clean tsan asan test-socle test-socle-rapide \
        unit unit-tsan unit-asan test test-journal test-journal-tsan test-journal-asan \
        sigpipe capacite help

## all              : compile ./serveur (+ ./client s'il existe), stubs si besoin
all: etat-modules $(CIBLES_ALL)

## etat-modules     : indique, pour chaque module, réel ou stub
etat-modules:
	@echo "Modules : protocole=$(if $(wildcard protocole.c),reel,STUB) etat=$(if $(wildcard etat.c),reel,absent) journal=$(if $(wildcard journal.c),reel,STUB) client=$(if $(wildcard client.c),reel,absent)"

## complet          : version finale, échoue si un module réel manque
complet:
	@if [ -n "$(MODULES_ABSENTS)" ]; then \
	    echo "Version complete impossible : modules absents : $(MODULES_ABSENTS)"; exit 1; fi
	$(MAKE) all

serveur: $(OBJ_SERVEUR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

client: $(OBJ_CLIENT)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

## tsan             : compile ./serveur_tsan avec ThreadSanitizer
tsan: serveur_tsan

serveur_tsan: $(OBJ_SERVEUR_TSAN)
	$(CC) $(CFLAGS) $(TSAN_FLAGS) -o $@ $^ $(LDFLAGS)

build/tsan/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(TSAN_FLAGS) $(DEPFLAGS) -c $< -o $@

## asan             : compile ./serveur_asan avec AddressSanitizer + UBSan
asan: serveur_asan

serveur_asan: $(OBJ_SERVEUR_ASAN)
	$(CC) $(CFLAGS) $(ASAN_FLAGS) -o $@ $^ $(LDFLAGS)

build/asan/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(ASAN_FLAGS) $(DEPFLAGS) -c $< -o $@

## test-socle       : tests du socle réseau R01..R14 -> tests/socle_resultats.txt
test-socle: all
	bash tests/socle_reseau.sh 2>&1 | tee tests/socle_resultats.txt

## test-socle-rapide: idem sans le test d'inactivité de 60 s (R11 en SKIP)
test-socle-rapide: all
	bash tests/socle_reseau.sh --rapide

## unit             : tests unitaires métier hors réseau (tests/test_protocole.c, Samy)
#  Lie le test avec les modules métier et le journal (réel ou stub), sans
#  serveur.c : le programme de test fournit lui-même serveur_clients_actifs().
unit:
	@if [ ! -f tests/test_protocole.c ]; then \
	    echo "tests/test_protocole.c absent : tests unitaires a ecrire (Samy)"; exit 1; fi
	$(MAKE) build/test_protocole
	./build/test_protocole
	@if command -v valgrind >/dev/null; then \
	    echo "valgrind --leak-check=full --track-fds=yes ./build/test_protocole"; \
	    valgrind -q --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all \
	        --track-fds=yes --error-exitcode=1 ./build/test_protocole; \
	else echo "valgrind absent : passage Valgrind de unit NON EXECUTE"; fi

## unit-tsan        : tests unitaires métier sous ThreadSanitizer
unit-tsan: build/tsan/test_protocole
	TSAN_OPTIONS="halt_on_error=1 $${TSAN_OPTIONS:-}" ./build/tsan/test_protocole

## unit-asan        : tests unitaires métier sous AddressSanitizer + UBSan
unit-asan: build/asan/test_protocole
	ASAN_OPTIONS="detect_leaks=1:abort_on_error=1:$${ASAN_OPTIONS:-}" \
	UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1:$${UBSAN_OPTIONS:-}" \
	    ./build/asan/test_protocole

build/test_protocole: build/tests/test_protocole.o $(SRC_METIER:%.c=build/%.o) $(SRC_JOURNAL:%.c=build/%.o)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

build/tsan/test_protocole: build/tsan/tests/test_protocole.o $(SRC_METIER:%.c=build/tsan/%.o) $(SRC_JOURNAL:%.c=build/tsan/%.o)
	$(CC) $(CFLAGS) $(TSAN_FLAGS) -o $@ $^ $(LDFLAGS)

build/asan/test_protocole: build/asan/tests/test_protocole.o $(SRC_METIER:%.c=build/asan/%.o) $(SRC_JOURNAL:%.c=build/asan/%.o)
	$(CC) $(CFLAGS) $(ASAN_FLAGS) -o $@ $^ $(LDFLAGS)

## test-journal     : tests unitaires du journal (tests/test_journal.c, Joseph), puis sous Valgrind
#  Lie le test avec journal.c seul (sans réseau). Valgrind est obligatoire
#  s'il est installé : toute erreur ou fuite fait échouer la cible.
test-journal: build/test_journal
	./build/test_journal
	@if command -v valgrind >/dev/null; then \
	    echo "valgrind --leak-check=full --track-fds=yes ./build/test_journal"; \
	    valgrind -q --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all \
	        --track-fds=yes --error-exitcode=1 ./build/test_journal; \
	else echo "valgrind absent : passage Valgrind de test-journal NON EXECUTE"; fi

## test-journal-tsan: tests unitaires du journal sous ThreadSanitizer
test-journal-tsan: build/tsan/test_journal
	TSAN_OPTIONS="halt_on_error=1 $${TSAN_OPTIONS:-}" ./build/tsan/test_journal

## test-journal-asan: tests unitaires du journal sous AddressSanitizer + UBSan
test-journal-asan: build/asan/test_journal
	ASAN_OPTIONS="detect_leaks=1:abort_on_error=1:$${ASAN_OPTIONS:-}" \
	UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1:$${UBSAN_OPTIONS:-}" \
	    ./build/asan/test_journal

build/test_journal: build/tests/test_journal.o build/journal.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

build/tsan/test_journal: build/tsan/tests/test_journal.o build/tsan/journal.o
	$(CC) $(CFLAGS) $(TSAN_FLAGS) -o $@ $^ $(LDFLAGS)

build/asan/test_journal: build/asan/tests/test_journal.o build/asan/journal.o
	$(CC) $(CFLAGS) $(ASAN_FLAGS) -o $@ $^ $(LDFLAGS)

## test             : recette officielle T1..T10 (tests/scenario.sh, Joseph)
test: all
	@if [ ! -f tests/scenario.sh ]; then \
	    echo "tests/scenario.sh absent : recette T1..T10 a ecrire (Joseph)"; exit 1; fi
	bash tests/scenario.sh 2>&1 | tee tests/resultats.txt

## sigpipe          : contre-expérience EX-09 (serveur sans protection) -> tests/sigpipe.txt
sigpipe: all
	bash tests/contre_experience_sigpipe.sh 2>&1 | tee tests/sigpipe.txt

## capacite         : mesures de capacité 4 / 50 / 200 clients -> tests/capacite.txt
capacite: all
	bash tests/capacite.sh 2>&1 | tee tests/capacite.txt

## clean            : supprime binaires et objets
clean:
	rm -rf build serveur client serveur_tsan serveur_asan

## help             : affiche cette aide
help:
	@grep -E '^## ' Makefile | sed 's/^## /  make /'

-include $(OBJ_SERVEUR:.o=.d) $(OBJ_CLIENT:.o=.d) build/tests/test_protocole.d \
         build/tests/test_journal.d build/tsan/tests/test_journal.d build/asan/tests/test_journal.d \
         build/tsan/tests/test_protocole.d build/asan/tests/test_protocole.d \
         $(OBJ_SERVEUR_TSAN:.o=.d) $(OBJ_SERVEUR_ASAN:.o=.d)
