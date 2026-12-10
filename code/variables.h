/* variables.h : variables du shell et expansion ($VAR, $(...), `...`). */
#ifndef OCSH_VARIABLES_H
#define OCSH_VARIABLES_H

#include "command.h"

void var_set(const char *name, const char *value, int exported);
const char *var_get(const char *name);
void var_export_words(Command *c);

/* expand.c */
char *command_subst(const char *cmd);
char *expand(const char *in);

#endif
