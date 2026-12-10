/* redirect.c : redirections avec dup2 (jalon 2) */
#include "common.h"
#include "command.h"
#include <fcntl.h>    /* open, O_RDONLY, O_WRONLY, O_CREAT... */

/*  Applique les redirections d'une commande.
 * IDÉE : les descripteurs 0 (stdin), 1 (stdout), 2 (stderr) sont des numéros.
 * open() donne un nouveau numéro fd ; dup2(fd, 1) fait pointer le numéro 1 vers
 * le même fichier. Après ça, tout ce que le programme écrit sur "stdout" va dans
 * le fichier. Le programme ne s'en rend pas compte. */
int apply_redirs(Command *c)
{
    for (int i = 0; i < c->nredir; i++) {
        Redir *r = &c->redirs[i];
        int flags;
        if (r->mode == 0) flags = O_RDONLY;                          // < : lecture
        else if (r->mode == 1) flags = O_WRONLY | O_CREAT | O_TRUNC; // > : créer/vider
        else flags = O_WRONLY | O_CREAT | O_APPEND;                  // >> : ajouter à la fin
        int fd = open(r->file, flags, 0644);   // 0644 : droits si le fichier est créé
        if (fd < 0) { perror(r->file); return -1; }
        dup2(fd, r->target);   // le descripteur 0 ou 1 pointe maintenant sur le fichier
        close(fd);             // l'ancien numéro ne sert plus
    }
    return 0;
}
