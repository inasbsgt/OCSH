/* alias.c : table des alias (jalon 2) */
#include "common.h"
#include "alias.h"

/* ALIAS : un nom "ocsh" qui est traduit en vraie commande Linux.
 * Ce sont de VRAIS programmes : on les lance donc avec fork + execvp. */
const char *aliases[][2] = {
    {"list", "ls"},   {"show", "cat"},   {"copy", "cp"},   {"move", "mv"},
    {"del", "rm"},    {"newdir", "mkdir"}, {"newfile", "touch"},
};
const size_t n_aliases = sizeof aliases / sizeof aliases[0];

/* Traduit un alias en vraie commande ("list" -> "ls") ; sinon renvoie name. */
const char *resolve_alias(const char *name)
{
    for (size_t i = 0; i < n_aliases; i++)
        if (!strcmp(name, aliases[i][0]))
            return aliases[i][1];
    return name;
}

