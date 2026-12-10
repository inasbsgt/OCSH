/* globals.h : état global du shell (défini dans globals.c). */
#ifndef OCSH_GLOBALS_H
#define OCSH_GLOBALS_H

#include <signal.h>
#include <sys/types.h>

extern int last_status;      /* $? : code de retour de la dernière commande */
extern pid_t last_bg;        /* $! : PID de la dernière commande lancée avec & */
extern int exit_requested;   /* passe à 1 quand on tape "quit" */
extern int exit_code;        /* code de sortie du shell */
extern int interactive;      /* 1 si on lit au clavier (terminal) */
extern sigset_t chld_set;    /* ensemble contenant seulement SIGCHLD (pour le bloquer) */
extern volatile sig_atomic_t interrupted;  /* mis à 1 par Ctrl+C */

#endif
