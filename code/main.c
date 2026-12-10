/* main.c : programme principal : choisit le mode (script, -c, interactif, stdin) */
#include "common.h"
#include "globals.h"
#include "shell.h"
#include "script.h"
#include "signaux.h"

int main(int argc, char **argv)
{
    signals_setup();                                     // Ctrl+C, SIGCHLD...
    char *src = NULL;
    if (argc >= 3 && !strcmp(argv[1], "-c")) {           // ocsh -c 'commande'
        src = xstrdup(argv[2]);
    } else if (argc >= 2) {                              // ocsh script.ocsh  (mode script)
        FILE *f = fopen(argv[1], "r");
        if (!f) { perror(argv[1]); return 127; }
        src = read_stream(f);
        fclose(f);
    } else if (isatty(STDIN_FILENO)) {                   // clavier : mode interactif
        interactive = 1;
        load_rc();                                       // ~/.ocshrc
        if (!exit_requested) interactive_loop();
    } else {                                             // stdin redirigé : echo "cmd" | ./ocsh
        src = read_stream(stdin);
    }
    if (src) {                                           // modes non interactifs : tout d'un coup
        run_source(src);
        free(src);
    }
    return exit_requested ? exit_code : last_status;
}
