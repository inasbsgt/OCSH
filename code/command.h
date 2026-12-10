/* command.h : structures Command / Redir et analyse d'une commande simple. */
#ifndef OCSH_COMMAND_H
#define OCSH_COMMAND_H

#include "common.h"

typedef struct {
    int target;      /* descripteur visé : 0 (entrée) ou 1 (sortie) */
    int mode;        /* 0 = '<' lecture, 1 = '>' écrasement, 2 = '>>' ajout */
    char *file;      /* nom du fichier */
} Redir;

typedef struct {
    char *argv[MAX_ARGS + 1];  /* mots de la commande, terminés par NULL (pour execvp) */
    int argc;                  /* nombre de mots */
    Redir redirs[MAX_REDIR];   /* redirections trouvées */
    int nredir;                /* nombre de redirections */
} Command;

/* parser.c */
char *parse_word(const char **pp);
int parse_command(const char *seg, Command *c);
void free_command(Command *c);
int split_pipeline(char *s, char **segs, int max);

/* redirect.c */
int apply_redirs(Command *c);

#endif
