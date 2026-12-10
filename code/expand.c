/* expand.c : substitution de commande $(...) (jalon 5) et expansion des variables (jalon 4) */
#include "common.h"
#include "variables.h"
#include "globals.h"
#include "script.h"
#include <signal.h>
#include <sys/wait.h>

/* Exécute cmd dans un ENFANT dont la sortie est reliée à un pipe, lit le pipe
 * et renvoie le texte produit (sans les retours à la ligne finaux). */
char *command_subst(const char *cmd)
{
    fflush(NULL);
    int fd[2];
    if (pipe(fd) < 0) { perror("pipe"); return xstrdup(""); }
    sigset_t old;
    sigprocmask(SIG_BLOCK, &chld_set, &old);     // le gestionnaire ne doit pas voler le code de retour de l'enfant
    pid_t pid = fork();
    if (pid == 0) {                              // ENFANT
        interactive = 0;                         // pas de terminal à gérer ici
        signal(SIGINT, SIG_DFL);
        sigprocmask(SIG_SETMASK, &old, NULL);
        close(fd[0]);                            // l'enfant n'a pas besoin du bout de lecture
        dup2(fd[1], 1);                          // sa sortie standard va dans le pipe
        close(fd[1]);
        run_source(cmd);                         // exécute la commande
        fflush(stdout);
        _exit(last_status);
    }
    close(fd[1]);                                // PARENT : ferme le bout d'écriture (sinon EOF jamais vu)
    Buf out = {0};
    char tmp[512];
    ssize_t r;
    while ((r = read(fd[0], tmp, sizeof tmp)) > 0 || (r < 0 && errno == EINTR))
        if (r > 0) buf_addn(&out, tmp, (size_t)r);   // lit tout ce que l'enfant a écrit
    close(fd[0]);
    int st;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
        ;
    sigprocmask(SIG_SETMASK, &old, NULL);
    char *res = buf_take(&out);
    size_t l = strlen(res);
    while (l && res[l - 1] == '\n') res[--l] = '\0';   // retire les retours à la ligne finaux
    return res;
}

/* expand : parcourt le texte et remplace
 *   $NOM  ${NOM}  $?  $!  $$   par leur valeur,
 *   $(cmd)  et  `cmd`          par la sortie de cmd.
 * Règles de guillemets : '...' = rien n'est remplacé ; "..." = remplacé.
 * Les guillemets sont CONSERVÉS ici : parse_word les enlèvera plus tard.
 * L'expansion se fait au DERNIER moment (à chaque exécution), donc dans une
 * boucle, $x prend la valeur courante à chaque tour. */
char *expand(const char *in)
{
    Buf out = {0};
    int in_dq = 0;                               // 1 si on est dans des "..."
    const char *p = in;
    while (*p) {
        char c = *p;
        if (c == '\\' && p[1]) {                 // \x : on garde tel quel (parse_word gèrera)
            buf_addc(&out, c); buf_addc(&out, p[1]); p += 2;
        } else if (c == '\'' && !in_dq) {        // '...' : copie sans rien remplacer
            const char *end = strchr(p + 1, '\'');
            size_t len = end ? (size_t)(end - p) + 1 : strlen(p);
            buf_addn(&out, p, len);
            p += len;
        } else if (c == '"') {                   // ouvre/ferme les guillemets doubles
            in_dq = !in_dq; buf_addc(&out, c); p++;
        } else if (c == '$' && p[1] == '(') {    // $(commande)
            int depth = 1;
            const char *q = p + 2;
            while (*q && depth) {                // cherche la ')' qui correspond
                if (*q == '(') depth++;
                else if (*q == ')') depth--;
                q++;
            }
            char *inner = slice(p + 2, (size_t)(q - (p + 2)) - (depth == 0 ? 1 : 0));
            char *res = command_subst(inner);    // exécute et récupère la sortie
            buf_add(&out, res);
            free(res); free(inner);
            p = q;
        } else if (c == '`') {                   // `commande`
            const char *q = strchr(p + 1, '`');
            size_t len = q ? (size_t)(q - (p + 1)) : strlen(p + 1);
            char *inner = slice(p + 1, len);
            char *res = command_subst(inner);
            buf_add(&out, res);
            free(res); free(inner);
            p += len + (q ? 2 : 1);
        } else if (c == '$' && p[1] == '{') {    // ${NOM}
            const char *q = strchr(p + 2, '}');
            if (!q) { buf_addc(&out, c); p++; continue; }   // pas de '}' : '$' littéral
            char *name = slice(p + 2, (size_t)(q - (p + 2)));
            buf_add(&out, var_get(name));
            free(name);
            p = q + 1;
        } else if (c == '$' && (p[1] == '?' || p[1] == '!' || p[1] == '$')) {   // $? $! $$
            char num[32];
            int v = p[1] == '?' ? last_status : p[1] == '!' ? (int)last_bg : (int)getpid();
            snprintf(num, sizeof num, "%d", v);
            buf_add(&out, num);
            p += 2;
        } else if (c == '$' && (isalpha((unsigned char)p[1]) || p[1] == '_')) {  // $NOM
            const char *q = p + 1;
            while (isalnum((unsigned char)*q) || *q == '_') q++;   // le nom s'arrête au 1er caractère interdit
            char *name = slice(p + 1, (size_t)(q - (p + 1)));
            buf_add(&out, var_get(name));
            free(name);
            p = q;
        } else {                                 // caractère ordinaire : copié tel quel
            buf_addc(&out, c);
            p++;
        }
    }
    return buf_take(&out);
}
