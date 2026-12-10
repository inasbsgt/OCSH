/* builtins.c : commandes internes (jalon 2) */
#include "common.h"
#include "builtins.h"
#include "alias.h"
#include "globals.h"
#include "history.h"
#include "jobs.h"
#include "variables.h"

/*  BUILTINS : commandes exécutées par le shell LUI-MÊME (pas de fork+exec).
 * "go" (cd) DOIT être un builtin : un chdir fait dans un enfant ne changerait
 * que le dossier de l'enfant, qui meurt aussitôt. Le dossier courant appartient
 * au processus ; pour changer celui du shell, c'est le shell qui doit chdir().
 * Même raison pour jobs / fg / bg : la table des jobs appartient au shell. */
const char *builtins[] = {"go", "quit", "path", "say", "info", "past",
                          "osinfo", "export", "jobs", "fg", "bg", NULL};

/* Vrai si name est un builtin. */
int is_builtin(const char *name)
{
    for (int i = 0; builtins[i]; i++)       // parcourt la liste
        if (!strcmp(name, builtins[i]))     // strcmp == 0 : textes identiques
            return 1;
    return 0;
}
/* Exécute un builtin et renvoie son code de retour (0 = succès). */
int run_builtin(Command *c)
{
    char **a = c->argv;       // raccourci : a[0] = nom, a[1].. = arguments
    if (!strcmp(a[0], "go")) {                 // ---- go : change de dossier (cd)
        const char *dir = c->argc > 1 ? a[1] : var_get("HOME"); // sans argument : $HOME
        if (chdir(dir) < 0) { perror("go"); return 1; }         // appel système chdir
        char *cwd = getcwd(NULL, 0);           // nouveau dossier courant
        if (cwd) { setenv("PWD", cwd, 1); free(cwd); }
        return 0;
    }
    if (!strcmp(a[0], "quit")) {               // ---- quit : quitte le shell (exit)
        exit_requested = 1;
        exit_code = c->argc > 1 ? atoi(a[1]) : last_status;  // code donné, sinon $?
        return exit_code;
    }
    if (!strcmp(a[0], "path")) {               // ---- path : affiche le dossier (pwd)
        char *cwd = getcwd(NULL, 0);
        if (!cwd) { perror("path"); return 1; }
        puts(cwd);
        free(cwd);
        return 0;
    }
    if (!strcmp(a[0], "say")) {                // ---- say : affiche ses arguments (echo)
        for (int i = 1; i < c->argc; i++) {
            if (i > 1) putchar(' ');           // un espace entre les mots
            fputs(a[i], stdout);
        }
        putchar('\n');
        return 0;
    }
    if (!strcmp(a[0], "info")) {               // ---- info : aide (help)
        puts("ocsh - mini-shell pédagogique (projet 3, UIR/ESIN)");
        puts("Builtins : go quit path say info past osinfo export jobs fg bg");
        puts("Alias    : list show copy move del newdir newfile");
        puts("Syntaxe  : cmd1 -> cmd2   <  >  >>  &   ;");
        puts("Jobs     : cmd &   Ctrl+Z (pause)   jobs   fg [%n]   bg [%n]");
        puts("Variables: NOM=valeur  $NOM  ${NOM}  $?  $!  $$   export NOM");
        puts("Substit. : $(commande)  ou  `commande`");
        puts("Scripts  : if/then/else/fi   for x in ...; do ...; done   while ...; do ...; done");
        return 0;
    }
    if (!strcmp(a[0], "past")) {               // ---- past : historique (history)
        history_print();
        return 0;
    }
    if (!strcmp(a[0], "osinfo")) {             // ---- osinfo : texte imposé par le sujet
        puts("Systèmes d’Exploitation -- UIR/ESIN");
        return 0;
    }
    if (!strcmp(a[0], "export")) {             // ---- export : variable visible des programmes lancés
        var_export_words(c);
        return 0;
    }
    if (!strcmp(a[0], "jobs")) {               // ---- jobs : liste les tâches de fond / arrêtées
        jobs_print();
        return 0;
    }
    if (!strcmp(a[0], "fg")) return job_fg(c);  // ---- fg : un job passe au premier plan
    if (!strcmp(a[0], "bg")) return job_bg(c);  // ---- bg : un job arrêté repart en arrière-plan
    return 1;   // ne devrait jamais arriver (is_builtin a déjà vérifié)
}
