/* jobs.c : attente et JOB CONTROL (option du jalon 6 : jobs, fg, bg, Ctrl+Z) */
#include "common.h"
#include "jobs.h"
#include "globals.h"
#include <signal.h>
#include <sys/wait.h>
#include <termios.h>  /* tcsetpgrp */

/*  LES IDÉES  :
 *   - Un JOB = un pipeline (une ou plusieurs commandes liées par ->).
 *   - Chaque job a son PROPRE GROUPE de processus (setpgid) : on peut envoyer un
 *     signal à tout le groupe d'un coup avec kill(-pgid, signal).
 *   - Le TERMINAL a un groupe "au premier plan" (tcsetpgrp) : seul ce groupe reçoit
 *     le clavier, Ctrl+C et Ctrl+Z. Le shell donne le terminal au job de premier
 *     plan, puis le reprend quand le job finit ou s'arrête.
 *   - Ctrl+Z envoie SIGTSTP au job : il s'ARRÊTE (pause). SIGCONT le fait repartir.
 *        jobs : liste les jobs     fg : un job passe au premier plan
 *        bg : un job arrêté repart en arrière-plan */

Job jobs[MAX_JOBS];   /* la table des jobs (utilisée aussi par signals.c) */

/* Vrai si tous les processus d'un job sont terminés (leur PID a été remis à 0). */
int all_dead(const Job *j)
{
    for (int k = 0; k < j->npids; k++)
        if (j->pids[k] != 0) return 0;      // un processus vit encore
    return 1;
}

/* Convertit le "status" brut de waitpid en code de retour de type shell. */
int wait_status(int st)
{
    if (WIFEXITED(st)) return WEXITSTATUS(st);      // fin normale : le code du programme
    if (WIFSIGNALED(st)) return 128 + WTERMSIG(st); // tué par un signal : 128 + n° du signal
    return 1;
}

/*  Attend un job de PREMIER PLAN : tous les processus du groupe pgid.
 * waitpid(-pgid, ...) = "attends n'importe quel enfant du groupe pgid".
 * WUNTRACED : waitpid nous réveille aussi si un enfant S'ARRÊTE (Ctrl+Z).
 * pids[] : on remet à 0 le PID de chaque processus qui se termine.
 * last   : PID de la dernière commande (son code de retour est celui du job).
 * *stopped passe à 1 si le job s'est arrêté au lieu de se terminer. */
int wait_group(pid_t pgid, pid_t last, volatile pid_t *pids, int n, int *stopped)
{
    int status = 0;
    *stopped = 0;
    for (;;) {
        int st;
        pid_t p = waitpid(-pgid, &st, WUNTRACED);
        if (p < 0) {
            if (errno == EINTR) {               // un signal a interrompu l'attente
                if (interrupted) kill(-pgid, SIGINT);   // Ctrl+C reçu par le shell (mode script) : on le transmet au job
                continue;                       // et on recommence à attendre
            }
            break;                              // ECHILD : plus aucun enfant dans ce groupe -> fini
        }
        if (WIFSTOPPED(st)) {                   // le job s'est arrêté (Ctrl+Z)
            *stopped = 1;
            status = 128 + WSTOPSIG(st);        // 128 + SIGTSTP (20) = 148
            break;
        }
        for (int k = 0; k < n; k++)             // ce processus est fini : on l'oublie
            if (pids[k] == p) pids[k] = 0;
        if (p == last) {                        // c'est la dernière commande : son code = code du job
            status = wait_status(st);
            if (WIFSIGNALED(st) && WTERMSIG(st) == SIGINT) {
                putchar('\n');                  // Ctrl+C : on passe à la ligne
                interrupted = 1;                // on le note : les boucles / la ligne en cours s'arrêtent
            }
        }
    }
    return status;
}

/* Range un nouveau job dans la table. Renvoie sa case (NULL si la table est pleine).
 * Appelée avec SIGCHLD bloqué : le gestionnaire ne peut pas lire la table à moitié remplie. */
Job *job_add(const pid_t *pids, int n, const char *text, int state)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        if (jobs[i].used) continue;             // case déjà prise : suivante
        Job *j = &jobs[i];
        j->id = i + 1;                          // la case 0 est le job [1], etc.
        j->pgid = pids[0];                      // le groupe porte le PID de la 1re commande
        j->npids = n;
        for (int k = 0; k < n; k++) j->pids[k] = pids[k];
        j->last_pid = pids[n - 1];
        j->state = state;
        snprintf(j->cmd, sizeof j->cmd, "%s", text);   // copie (tronquée si trop longue)
        j->used = 1;                            // en DERNIER : la case devient visible
        return j;
    }
    return NULL;
}

static const char *state_name(int s)
{
    return s == JOB_RUNNING ? "Running" : s == JOB_STOPPED ? "Stopped" : "Done";
}

/* Affiche les jobs terminés (appelé avant chaque prompt) puis les oublie. */
void print_done_notices(void)
{
    sigset_t old;
    sigprocmask(SIG_BLOCK, &chld_set, &old);    // pas de SIGCHLD pendant qu'on lit la table
    for (int i = 0; i < MAX_JOBS; i++)
        if (jobs[i].used && jobs[i].state == JOB_DONE) {
            printf("[%d] Done      %s\n", jobs[i].id, jobs[i].cmd);
            jobs[i].used = 0;                   // case libérée
        }
    sigprocmask(SIG_SETMASK, &old, NULL);
}

/* Builtin jobs : liste les jobs. */
void jobs_print(void)
{
    sigset_t old;
    sigprocmask(SIG_BLOCK, &chld_set, &old);
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].used) continue;
        printf("[%d] %-8s %s\n", jobs[i].id, state_name(jobs[i].state), jobs[i].cmd);
        if (jobs[i].state == JOB_DONE) jobs[i].used = 0;   // un job fini est annoncé une seule fois
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
}

/* Trouve le job visé par "fg" / "bg" :  fg 2   fg %2   ou   fg (le dernier job). */
static Job *job_find(Command *c)
{
    int want = 0;                               // numéro demandé (0 = pas de numéro)
    if (c->argc > 1) {
        const char *s = c->argv[1];
        if (*s == '%') s++;                     // "%2" et "2" veulent dire la même chose
        want = atoi(s);
    }
    Job *last = NULL;
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].used || jobs[i].state == JOB_DONE) continue;
        if (want == 0) last = &jobs[i];                 // sans numéro : on retient le dernier de la table
        else if (jobs[i].id == want) return &jobs[i];   // avec numéro : c'est celui-là
    }
    return last;
}

/* Builtin fg : ramène un job au premier plan et l'attend. */
int job_fg(Command *c)
{
    sigset_t old;
    sigprocmask(SIG_BLOCK, &chld_set, &old);    // on attend nous-mêmes : le gestionnaire ne doit pas "voler" le code de retour
    Job *j = job_find(c);
    if (!j) {
        fprintf(stderr, "fg: aucun job\n");
        sigprocmask(SIG_SETMASK, &old, NULL);
        return 1;
    }
    printf("%s\n", j->cmd);                     // comme Bash : on rappelle la commande
    fflush(stdout);
    j->state = JOB_RUNNING;
    if (interactive) tcsetpgrp(STDIN_FILENO, j->pgid);   // le job reçoit le clavier
    kill(-j->pgid, SIGCONT);                    // s'il était arrêté, on le relance (sans effet sinon)
    int stopped;
    int status = wait_group(j->pgid, j->last_pid, j->pids, j->npids, &stopped);
    if (interactive) tcsetpgrp(STDIN_FILENO, getpgrp()); // le shell reprend le clavier
    if (stopped) {                              // arrêté de nouveau (Ctrl+Z) : on le garde dans la table
        j->state = JOB_STOPPED;
        printf("\n[%d]+ Stopped   %s\n", j->id, j->cmd);
        interrupted = 1;                        // le reste de la ligne est abandonné
    } else {
        j->used = 0;                            // terminé : on libère la case
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return status;
}

/* Builtin bg : relance un job ARRÊTÉ en arrière-plan (sans l'attendre). */
int job_bg(Command *c)
{
    sigset_t old;
    sigprocmask(SIG_BLOCK, &chld_set, &old);
    Job *j = job_find(c);
    int st = 0;
    if (!j) {
        fprintf(stderr, "bg: aucun job\n");
        st = 1;
    } else if (j->state != JOB_STOPPED) {
        fprintf(stderr, "bg: le job %d tourne déjà\n", j->id);
        st = 1;
    } else {
        j->state = JOB_RUNNING;
        kill(-j->pgid, SIGCONT);                // SIGCONT à tout le groupe : il repart
        printf("[%d] %s &\n", j->id, j->cmd);
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return st;
}
