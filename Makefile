CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2
LDLIBS = -lm

LIB_SRC = config.c capteur.c alertes.c journal.c stats.c
LIB_OBJ = $(LIB_SRC:.c=.o)
CIBLE = controleur
TESTS = tests_unitaires

.PHONY: all test clean

all: $(CIBLE)

$(CIBLE): main.o $(LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

$(TESTS): tests.o $(LIB_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test: $(TESTS)
	./$(TESTS)

%.o: %.c controleur.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f *.o $(CIBLE) $(TESTS) journal.txt rapport_journalier.txt tmp_test_*.txt
