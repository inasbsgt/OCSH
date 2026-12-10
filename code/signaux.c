/* signals.c : signaux (jalon 3) : SIGINT, SIGCHLD, SIGTSTP, SIGTTIN, SIGTTOU */
#include "common.h"
#include "signaux.h"
#include "globals.h"
#include "jobs.h"
#include <signal.h>   /* sigaction, sigprocmask, SIGINT, SIGCHLD */
#include <sys/wait.h> /* waitpid, WIFEXITED, WEXITSTATUS... */

/*  SIGINT (Ctrl+C) : le shell ne doit PAS mourir. Le gestionnaire note
 * seulement qu'un Ctrl+C a eu lieu. Les enfants, eux, remettent le comportement
 * par défaut (ils meurent). Avec le job control, chaque pipeline a son PROPRE
 * groupe de processus : le terminal envoie Ctrl+C seulement au groupe qui est
 * au premier plan (le job en cours), pas au shell. */
static void on_sigint(int sig)
{
    (void)sig;         // paramètre non utilisé
    interrupted = 1;   // on note juste l'événement (un gestionnaire doit rester court)
}

/* SIGCHLD : le noyau l'envoie au parent quand un enfant se termine OU
 * s'arrête. Un enfant terminé que personne n'a "attendu" reste ZOMBIE (entrée
 * dans la table des processus). Le gestionnaire appelle waitpid(-1, WNOHANG)
 * en boucle pour ramasser tous les enfants de fond, sans jamais bloquer, et met
 * à jour l'état du job concerné (Stopped ou Done). */
static void on_sigchld(int sig)
{
    (void)sig;
    int saved = errno;                  // un gestionnaire doit préserver errno
    int st;
    pid_t p;
    // -1 : n'importe quel enfant ; WNOHANG : ne bloque pas ; WUNTRACED : signale aussi les enfants ARRÊTÉS
    while ((p = waitpid(-1, &st, WNOHANG | WUNTRACED)) > 0) {
        for (int i = 0; i < MAX_JOBS; i++) {          // à quel job appartient ce processus ?
            if (!jobs[i].used) continue;
            for (int k = 0; k < jobs[i].npids; k++) {
                if (jobs[i].pids[k] != p) continue;   // pas lui
                if (WIFSTOPPED(st)) {
                    jobs[i].state = JOB_STOPPED;      // il vient de s'arrêter (pause)
                } else {
                    jobs[i].pids[k] = 0;              // il est terminé : on l'oublie
                    if (all_dead(&jobs[i]))
                        jobs[i].state = JOB_DONE;     // tout le pipeline est fini
                }
            }
        }
    }
    errno = saved;
}

/* Installe les gestionnaires avec sigaction. */
void signals_setup(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = on_sigint;
    sa.sa_flags = 0;                       // pas de SA_RESTART : read() est interrompu par Ctrl+C
    sigaction(SIGINT, &sa, NULL);
    sa.sa_handler = on_sigchld;
    sa.sa_flags = SA_RESTART;              // redémarre les appels interrompus ; pas de SA_NOCLDSTOP : on veut voir les arrêts
    sigaction(SIGCHLD, &sa, NULL);
    signal(SIGTSTP, SIG_IGN);              // Ctrl+Z ne doit pas figer le SHELL (il arrête les jobs : voir run_child)
    signal(SIGTTIN, SIG_IGN);              // sinon le shell serait arrêté quand il lit le clavier depuis l'arrière-plan
    signal(SIGTTOU, SIG_IGN);              // sinon tcsetpgrp() (reprendre le terminal) arrêterait le shell
    sigemptyset(&chld_set);
    sigaddset(&chld_set, SIGCHLD);         // ensemble {SIGCHLD}, utilisé pour le bloquer
}
