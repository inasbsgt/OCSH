/* shell.h : boucle principale (REPL) et chargement de ~/.ocshrc. */
#ifndef OCSH_SHELL_H
#define OCSH_SHELL_H

#include <stdio.h>

char *read_stream(FILE *f);
void load_rc(void);
void interactive_loop(void);

#endif
