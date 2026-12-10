/* alias.h : alias (list -> ls, show -> cat...). */
#ifndef OCSH_ALIAS_H
#define OCSH_ALIAS_H

#include "common.h"

extern const char *aliases[][2];   /* {nom ocsh, vraie commande} */
extern const size_t n_aliases;     /* nombre d'alias */

const char *resolve_alias(const char *name);

#endif
