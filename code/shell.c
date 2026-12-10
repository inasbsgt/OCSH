/* shell.c : fichiers, ~/.ocshrc et boucle principale REPL (jalons 1 et 5) */
#include "common.h"
#include "shell.h"
#include "globals.h"
#include "history.h"
#include "jobs.h"
#include "lineedit.h"
#include "script.h"

/* Lit tout un flux (fichier ou stdin) en mémoire. */
char *read_stream(FILE *f)
{
    Buf b = {0};
    char tmp[4096];
    size_t r;
    while ((r = fread(tmp, 1, sizeof tmp, f)) > 0)
        buf_addn(&b, tmp, r);
    return buf_take(&b);
}

/* Lit ~/.ocshrc et l'exécute comme un petit script (s'il existe). */
void load_rc(void)
{
    char *path = home_file(".ocshrc");
    FILE *f = path ? fopen(path, "r") : NULL;
    if (f) {
        char *src = read_stream(f);
        fclose(f);
        run_source(src);
        free(src);
    }
    free(path);
}

/*  LE REPL : Read -> Eval -> Print -> Loop.
 *   lecture d'une ligne -> (si incomplète : on relit) -> historique -> exécution. */
void interactive_loop(void)
{
    history_load();
    while (!exit_requested) {
        print_done_notices();                            // annonce les tâches de fond finies
        interrupted = 0;
        Buf src = {0};                                   // la commande en cours (peut tenir sur plusieurs lignes)
        for (;;) {
            char *line = read_line(src.len ? "...> " : "ocsh> ");
            if (!line) {
                if (interrupted) {                       // Ctrl+C : on abandonne la saisie
                    interrupted = 0;
                    last_status = 130;
                    free(src.s);
                    break;                               // retour au prompt
                }
                free(src.s);                             // Ctrl+D : fin du shell
                exit_requested = 1;
                exit_code = last_status;
                break;
            }
            buf_add(&src, line);
            buf_addc(&src, '\n');
            free(line);
            if (is_incomplete(src.s))
                continue;                                // il manque la suite : on lit une ligne de plus
            while (src.len && src.s[src.len - 1] == '\n') src.s[--src.len] = '\0';
            /* historique : une commande sur plusieurs lignes est stockée sur une seule */
            char *one = xstrdup(src.s);
            for (char *p = one; *p; p++)
                if (*p == '\n') *p = ';';
            history_add(one);
            free(one);
            run_source(src.s);                           // EXÉCUTION
            free(src.s);
            break;
        }
    }
    history_save();
}
