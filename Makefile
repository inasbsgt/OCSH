CC = gcc  # compilateur C

# -Wall -Wextra : affiche tous les avertissements ; -O2 : code optimisé
CFLAGS = -Wall -Wextra -O2

# SRC : tous les fichiers .c du dossier code/ (main.c, signaux.c, alias.c, ...)
# HDR : tous les fichiers .h (si l'un d'eux change, make recompile)
SRC = $(wildcard code/*.c)
HDR = $(wildcard code/*.h)

all: ocsh # cible par défaut : "make" construit ocsh

# On compile tous les .c ensemble et on les relie en un seul exécutable ./ocsh
ocsh: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o ocsh $(SRC)

clean:
	rm -f ocsh

# all et clean sont des actions, pas des fichiers
.PHONY: all clean

# all fait la compilation de tous les fichiers de code/ et crée l'exécutable ./ocsh.
# clean supprime l'exécutable ./ocsh.
# .phony indique que all et clean sont des cibles qui ne correspondent pas à des fichiers.