/* common.h : constantes, types de base et outils généraux.
 * Inclus en PREMIER par tous les .c : il active les fonctions POSIX
 * (sigaction, getline, setenv...) avant tout autre #include système. */
#ifndef OCSH_COMMON_H
#define OCSH_COMMON_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L /* active les fonctions POSIX : sigaction, getline, setenv... */
#endif

#include <ctype.h>    /* isspace, isalnum, isalpha */
#include <errno.h>    /* errno, EINTR, ENOENT */
#include <stdio.h>    /* printf, fprintf, fopen... */
#include <stdlib.h>   /* malloc, free, exit, getenv, setenv */
#include <string.h>   /* strlen, strcmp, strdup, memcpy... */
#include <sys/types.h>/* pid_t */
#include <unistd.h>   /* fork, execvp, pipe, dup2, chdir, getcwd, read, write */

#define MAX_ARGS 128   /* nombre max de mots dans une commande */
#define MAX_REDIR 8    /* nombre max de redirections dans une commande */
#define MAX_PIPE 16    /* nombre max de commandes dans un pipeline a -> b -> c */
#define MAX_VARS 256   /* nombre max de variables du shell */
#define MAX_HIST 500   /* nombre max d'entrées d'historique */
#define MAX_LINE 1024  /* taille max d'une ligne tapée au clavier */
#define MAX_CAND 256   /* nombre max de propositions de complétion */
#define MAX_JOBS 32    /* nombre max de jobs (tâches de fond / arrêtées) suivis en même temps */

/* Buffer de texte qui grandit tout seul. */
typedef struct {
    char *s;           /* le texte (terminé par '\0') */
    size_t len, cap;   /* longueur utilisée / mémoire réservée */
} Buf;

/* ---- utils.c : mémoire et texte ---- */
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *slice(const char *s, size_t n);
void buf_addn(Buf *b, const char *s, size_t n);
void buf_add(Buf *b, const char *s);
void buf_addc(Buf *b, char c);
char *buf_take(Buf *b);

#endif
