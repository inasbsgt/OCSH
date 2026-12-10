/* jobs.h : table des jobs, attente de groupe, builtins jobs / fg / bg. */
#ifndef OCSH_JOBS_H
#define OCSH_JOBS_H

#include "common.h"
#include "command.h"
#include <signal.h>

#define JOB_RUNNING 0   /* le job tourne */
#define JOB_STOPPED 1   /* le job est en pause (Ctrl+Z) */
#define JOB_DONE    2   /* le job est terminé (à annoncer puis à oublier) */

typedef struct {
    int used;                         /* 1 si la case est occupée, 0 si libre */
    int id;                           /* numéro affiché : [1], [2]... */
    pid_t pgid;                       /* groupe de processus du job (= PID de sa 1re commande) */
    volatile pid_t pids[MAX_PIPE];    /* PID de chaque commande du pipeline (0 = déjà terminée) */
    int npids;                        /* nombre de commandes dans le pipeline */
    pid_t last_pid;                   /* PID de la dernière commande : son code de retour = celui du job */
    volatile sig_atomic_t state;      /* JOB_RUNNING / JOB_STOPPED / JOB_DONE */
    char cmd[128];                    /* texte de la commande (pour l'affichage) */
} Job;

extern Job jobs[MAX_JOBS];

int all_dead(const Job *j);
int wait_status(int st);
int wait_group(pid_t pgid, pid_t last, volatile pid_t *pids, int n, int *stopped);
Job *job_add(const pid_t *pids, int n, const char *text, int state);
void print_done_notices(void);
void jobs_print(void);
int job_fg(Command *c);
int job_bg(Command *c);

#endif
