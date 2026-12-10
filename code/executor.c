/* executor.c : lancement fork + pipe + dup2 + execvp + waitpid, et exécution d'UNE instruction */
#include "common.h"
#include "executor.h"
#include "builtins.h"
#include "alias.h"
#include "globals.h"
#include "jobs.h"
#include "variables.h"
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <termios.h>

/* Code exécuté par l'ENFANT (après fork) pour la commande numéro i du pipeline.
 * pgid : groupe du pipeline (0 pour la 1re commande = elle crée le groupe).
 * Ne retourne jamais : l'enfant fait exec ou _exit. */
static void run_child(Command *c, int i, int n, int fds[][2], int background, sigset_t *old, pid_t pgid)
{
    /* Groupe de processus : chaque pipeline a son propre groupe. */
    setpgid(0, pgid);                           // 0 : je crée un nouveau groupe (je suis la 1re commande) ; sinon je rejoins celui de la 1re
    if (interactive && !background)
        tcsetpgrp(STDIN_FILENO, getpgrp());     // premier plan : mon groupe prend le clavier (sinon SIGTTIN)

    /* Remettre les signaux comme un programme normal les attend. */
    signal(SIGINT, SIG_DFL);                    // Ctrl+C tue l'enfant (pas le shell)
    signal(SIGCHLD, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);                   // Ctrl+Z peut arrêter l'enfant (le shell, lui, l'ignore)
    signal(SIGTTIN, SIG_DFL);                   // SIG_IGN est hérité par exec : on le remet par défaut
    signal(SIGTTOU, SIG_DFL);
    sigprocmask(SIG_SETMASK, old, NULL);        // débloque SIGCHLD (le masque est hérité par exec !)

    /* Brancher les pipes. Le pipe a deux bouts : fds[k][0] lecture, fds[k][1] écriture.
     * Commande i lit ce que la commande i-1 écrit, et écrit pour la commande i+1. */
    int has_input = 0;
    for (int k = 0; k < c->nredir; k++)
        if (c->redirs[k].target == 0) has_input = 1;
    if (i > 0)
        dup2(fds[i - 1][0], 0);                 // stdin  <- sortie du pipe précédent
    else if (background && !has_input) {        // 1re commande en fond : pas de clavier
        int nul = open("/dev/null", O_RDONLY);
        dup2(nul, 0);
        close(nul);
    }
    if (i < n - 1)
        dup2(fds[i][1], 1);                     // stdout -> entrée du pipe suivant
    for (int k = 0; k < n - 1; k++) {           // IMPORTANT : fermer TOUS les bouts de pipe,
        close(fds[k][0]);                       // sinon le lecteur ne verrait jamais la fin
        close(fds[k][1]);                       // de fichier (EOF) et attendrait pour toujours
    }

    /* Redirections > >> < (elles l'emportent sur les pipes). */
    if (apply_redirs(c) < 0)
        _exit(1);

    /* Soit un builtin (dans l'enfant, utile dans un pipe), soit un vrai programme. */
    if (is_builtin(c->argv[0])) {
        int st = run_builtin(c);
        fflush(stdout);                         // vide le tampon avant _exit (qui ne le fait pas)
        _exit(st);
    }
    const char *shown = c->argv[0];             // nom tapé (pour le message d'erreur)
    c->argv[0] = (char *)resolve_alias(c->argv[0]);   // list -> ls, etc.
    execvp(c->argv[0], c->argv);                // REMPLACE le programme de l'enfant par celui-ci
    /* Si on arrive ici, exec a ÉCHOUÉ (sinon le code de l'enfant n'existe plus). */
    if (errno == ENOENT)
        fprintf(stderr, "ocsh: %s: commande introuvable\n", shown);
    else
        fprintf(stderr, "ocsh: %s: %s\n", shown, strerror(errno));
    _exit(errno == ENOENT ? 127 : 126);         // 127 : introuvable ; 126 : non exécutable
}

/* Lance un pipeline de n commandes. Renvoie le code de retour (de la dernière).
 * text : la commande telle qu'elle a été tapée (pour l'afficher dans "jobs"). */
static int launch_pipeline(Command *cmds, int n, int background, const char *text)
{
    fflush(NULL);   // vide les tampons AVANT fork, sinon l'enfant recopierait du texte en attente

    /* CAS 1 : un builtin seul, au premier plan -> exécuté dans le PARENT.
     * (go, quit, export, jobs, fg, bg doivent agir sur le shell lui-même.) On sauvegarde 0 et 1
     * avec dup(), on applique les redirections, puis on restaure. */
    if (n == 1 && !background && is_builtin(cmds[0].argv[0])) {
        int save0 = dup(0), save1 = dup(1);     // copies des vrais stdin/stdout
        int st = apply_redirs(&cmds[0]) < 0 ? 1 : run_builtin(&cmds[0]);
        fflush(stdout);                         // écrit dans le fichier AVANT de restaurer
        dup2(save0, 0);                         // on remet le vrai clavier
        dup2(save1, 1);                         // on remet le vrai écran
        close(save0);
        close(save1);
        return st;
    }

    /* CAS 2 : le cas général. On crée n-1 pipes, puis n enfants. */
    int fds[MAX_PIPE][2];
    pid_t pids[MAX_PIPE];
    for (int i = 0; i < n - 1; i++)
        if (pipe(fds[i]) < 0) {                 // pipe() : crée un canal fds[i][0] (lecture) / fds[i][1] (écriture)
            perror("pipe");
            return 1;
        }
    sigset_t old;
    sigprocmask(SIG_BLOCK, &chld_set, &old);    // bloque SIGCHLD : le gestionnaire ne doit pas
                                                // "voler" le code de retour d'un enfant de premier plan
    pid_t pgid = 0;                             // groupe du pipeline (0 = pas encore créé)
    int started = 0;                            // nombre d'enfants réellement créés
    for (int i = 0; i < n; i++) {
        pid_t pid = fork();                     // duplique le processus : 2 processus à partir d'ici
        if (pid < 0) { perror("fork"); break; }
        if (pid == 0)
            run_child(&cmds[i], i, n, fds, background, &old, pgid);   // ENFANT (fork a renvoyé 0)
        if (pgid == 0) pgid = pid;              // PARENT : la 1re commande est le chef du groupe
        setpgid(pid, pgid);                     // le parent range aussi l'enfant dans le groupe (évite une course avec l'enfant)
        pids[started++] = pid;
    }
    for (int i = 0; i < n - 1; i++) {           // le parent n'utilise pas les pipes : il les ferme
        close(fds[i][0]);
        close(fds[i][1]);
    }

    int status = 0;
    if (started == 0) {                         // aucun fork n'a marché
        status = 1;
    } else if (background) {                    // [BLOC] arrière-plan : on N'ATTEND PAS
        last_bg = pids[started - 1];            // $! = PID de la dernière commande
        Job *j = job_add(pids, started, text, JOB_RUNNING);   // on retient le job (pour jobs / fg / bg)
        if (!j) fprintf(stderr, "ocsh: trop de jobs, celui-ci ne sera pas suivi\n");
        else if (interactive)
            printf("[%d] %d\n", j->id, (int)last_bg);
    } else {                                    // [BLOC] premier plan : on attend le job
        if (interactive) tcsetpgrp(STDIN_FILENO, pgid);      // le job reçoit le clavier
        int stopped;
        status = wait_group(pgid, pids[started - 1], pids, started, &stopped);
        if (interactive) tcsetpgrp(STDIN_FILENO, getpgrp()); // le shell reprend le clavier
        if (stopped) {                          // Ctrl+Z : le job est en pause, on le range dans la table
            Job *j = job_add(pids, started, text, JOB_STOPPED);
            if (j) printf("\n[%d]+ Stopped   %s\n", j->id, j->cmd);
            interrupted = 1;                    // le reste de la ligne est abandonné
        }
        if (started < n) status = 1;            // un fork a échoué
    }
    sigprocmask(SIG_SETMASK, &old, NULL);       // on débloque SIGCHLD (zombies de fond ramassés)
    return status;
}

/* Vrai si le mot est de la forme NOM=valeur (renvoie un pointeur sur le '='). */
char *is_assignment(char *w)
{
    if (!(isalpha((unsigned char)w[0]) || w[0] == '_'))
        return NULL;                            // un nom commence par une lettre ou _
    char *p = w;
    while (isalnum((unsigned char)*p) || *p == '_') p++;   // avance dans le nom
    return *p == '=' ? p : NULL;
}

/* Exécute UNE instruction (pas de ';' dedans) : expansion, découpage sur ->,
 * analyse, lancement. Renvoie son code de retour. */
int exec_statement(const char *stmt)
{
    char *e = expand(stmt);                     // étape 2 : $VAR, $?, $(...) remplacés

    /* Un '&' final = arrière-plan. On le retire du texte. */
    size_t l = strlen(e);
    while (l && isspace((unsigned char)e[l - 1])) e[--l] = '\0';   // retire les espaces de fin
    int bg = 0;
    if (l && e[l - 1] == '&') { bg = 1; e[--l] = '\0'; }
    while (l && isspace((unsigned char)e[l - 1])) e[--l] = '\0';   // retire les espaces avant le '&'

    char text[128];                             // copie du texte COMPLET (pour "jobs") : split_pipeline va le découper
    snprintf(text, sizeof text, "%s", e);

    /* Découpage sur "->" puis analyse de chaque case. */
    char *segs[MAX_PIPE];
    int n = split_pipeline(e, segs, MAX_PIPE);
    if (n < 0) {
        fprintf(stderr, "ocsh: trop de commandes dans le pipeline\n");
        free(e);
        return last_status = 2;
    }
    Command cmds[MAX_PIPE];
    memset(cmds, 0, sizeof cmds);               // tout à zéro : argc = 0, nredir = 0...
    int ok = 1;
    for (int i = 0; i < n && ok; i++) {
        if (parse_command(segs[i], &cmds[i]) < 0)
            ok = 0;
        else if (cmds[i].argc == 0 && n > 1) {  // "a -> -> b" ou "a ->" : case vide
            fprintf(stderr, "ocsh: erreur de syntaxe : commande attendue\n");
            ok = 0;
        }
    }
    int st;
    if (!ok) {
        st = 2;                                 // 2 = erreur de syntaxe
    } else if (n == 1 && cmds[0].argc == 0) {
        st = last_status;                       // ligne vide (ou variable vide) : on ne fait rien
    } else if (n == 1 && cmds[0].argc == 1 && cmds[0].nredir == 0 && !bg
               && is_assignment(cmds[0].argv[0])) {
        char *eq = is_assignment(cmds[0].argv[0]);   // affectation  NOM=valeur
        *eq = '\0';                                  // coupe : argv[0] = nom, eq+1 = valeur
        var_set(cmds[0].argv[0], eq + 1, 0);
        st = 0;
    } else {
        st = launch_pipeline(cmds, n, bg, text); // le vrai travail : fork/exec/wait
    }
    for (int i = 0; i < n; i++) free_command(&cmds[i]);
    free(e);
    return last_status = st;                    // $? = code de cette commande
}
