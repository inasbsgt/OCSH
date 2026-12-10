/* builtins.h : commandes internes. */
#ifndef OCSH_BUILTINS_H
#define OCSH_BUILTINS_H

#include "command.h"

extern const char *builtins[];     /* liste des builtins, terminée par NULL */

int is_builtin(const char *name);
int run_builtin(Command *c);

#endif
