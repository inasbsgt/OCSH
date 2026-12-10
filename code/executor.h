/* executor.h : lancement des commandes (fork / pipe / dup2 / execvp / wait). */
#ifndef OCSH_EXECUTOR_H
#define OCSH_EXECUTOR_H

#include "command.h"

char *is_assignment(char *w);
int exec_statement(const char *stmt);

#endif
