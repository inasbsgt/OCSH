/* globals.c : ÉTAT GLOBAL DU SHELL */
#include "common.h"
#include "globals.h"

int last_status = 0;      /* $? : code de retour de la dernière commande */
pid_t last_bg = 0;        /* $! : PID de la dernière commande lancée avec & */
int exit_requested = 0;   /* passe à 1 quand on tape "quit" */
int exit_code = 0;        /* code de sortie du shell */
int interactive = 0;      /* 1 si on lit au clavier (terminal) */
sigset_t chld_set;        /* ensemble contenant seulement SIGCHLD (pour le bloquer) */
/* volatile sig_atomic_t : variable modifiée par un gestionnaire de signal */
volatile sig_atomic_t interrupted = 0;  /* mis à 1 par Ctrl+C (reçu par le shell, ou subi par une commande) */
