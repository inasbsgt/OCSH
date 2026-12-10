/* script.c : découpage en instructions et blocs if/for/while (jalon 6) */
#include "common.h"
#include "script.h"
#include "executor.h"
#include "globals.h"
#include "variables.h"

/* Tableau dynamique de "statements" (instructions). */
typedef struct {
    char **v;
    int n, cap;
} Stmts;

static void stmts_append(Stmts *s, char *owned)
{
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 16;
        s->v = xrealloc(s->v, (size_t)s->cap * sizeof *s->v);
    }
    s->v[s->n++] = owned;
}
/* Ajoute une instruction (espaces retirés). Si elle commence par then/else/do
 * suivi d'une commande ("then say yes"), on sépare : "then" puis "say yes".
 * Ainsi les blocs sont toujours "mot-clé seul" + instructions. */
static void stmts_push(Stmts *s, const char *text)
{
    while (isspace((unsigned char)*text)) text++;
    size_t l = strlen(text);
    while (l && isspace((unsigned char)text[l - 1])) l--;
    if (!l) return;                                      // instruction vide : ignorée
    char *t = slice(text, l);
    const char *kws[] = {"then", "else", "do", NULL};
    for (int k = 0; kws[k]; k++) {
        size_t kl = strlen(kws[k]);
        if (!strncmp(t, kws[k], kl) && isspace((unsigned char)t[kl])) {
            stmts_append(s, xstrdup(kws[k]));            // le mot-clé seul
            stmts_push(s, t + kl);                       // puis le reste
            free(t);
            return;
        }
    }
    stmts_append(s, t);
}

/* Coupe un texte (script ou ligne) en instructions, aux ';', aux retours
 * à la ligne et après chaque '&'. On ne coupe PAS à l'intérieur de guillemets,
 * de $( ) ou de `...`. Les commentaires (# jusqu'à la fin de ligne) sont ignorés.
 * *unterminated = 1 si un guillemet / $( / ` reste ouvert. */
static void split_statements(const char *src, Stmts *out, int *unterminated)
{
    Buf cur = {0};
    char q = 0;                 // guillemet ouvert
    int paren = 0, bt = 0;      // profondeur de $( ) ; dans des `...` ?
    for (const char *p = src; *p; p++) {
        char c = *p;
        if (q) {                                          // dans des guillemets : tout est copié
            buf_addc(&cur, c);
            if (c == '\\' && q == '"' && p[1]) buf_addc(&cur, *++p);
            else if (c == q) q = 0;
            continue;
        }
        if (c == '\\' && p[1]) { buf_addc(&cur, c); buf_addc(&cur, *++p); continue; }
        if (c == '\'' || c == '"') { q = c; buf_addc(&cur, c); continue; }
        if (c == '`') { bt = !bt; buf_addc(&cur, c); continue; }
        if (c == '$' && p[1] == '(') { paren++; buf_addc(&cur, c); buf_addc(&cur, *++p); continue; }
        if (c == ')' && paren > 0) { paren--; buf_addc(&cur, c); continue; }
        if (paren > 0 || bt) { buf_addc(&cur, c); continue; }   // dans $( ) ou `...` : copié
        if (c == '#' && (cur.len == 0 || isspace((unsigned char)cur.s[cur.len - 1]))) {
            while (p[1] && p[1] != '\n') p++;             // commentaire : saute jusqu'à la fin de ligne
            continue;
        }
        if (c == ';' || c == '\n' || c == '&') {          // séparateur d'instructions
            if (c == '&') buf_addc(&cur, c);              // le '&' reste (il signifie arrière-plan)
            stmts_push(out, cur.s ? cur.s : "");
            cur.len = 0;
            if (cur.s) cur.s[0] = '\0';
            continue;
        }
        buf_addc(&cur, c);
    }
    if (unterminated) *unterminated = (q != 0) || paren > 0 || bt;
    stmts_push(out, cur.s ? cur.s : "");
    free(cur.s);
}

static void stmts_free(Stmts *s)
{
    for (int i = 0; i < s->n; i++) free(s->v[i]);
    free(s->v);
    s->v = NULL;
    s->n = s->cap = 0;
}

/* Vrai si l'instruction s commence par le mot kw (suivi d'un espace ou de la fin). */
static int first_word_is(const char *s, const char *kw)
{
    size_t l = strlen(kw);
    return !strncmp(s, kw, l) && (s[l] == '\0' || isspace((unsigned char)s[l]));
}
static int is_opener(const char *s) { return first_word_is(s, "if") || first_word_is(s, "for") || first_word_is(s, "while"); }
static int is_closer(const char *s) { return first_word_is(s, "fi") || first_word_is(s, "done"); }

/* Trouve le "fi" / "done" qui ferme le bloc ouvert à l'indice i (en comptant
 * les blocs imbriqués). Renvoie -1 s'il manque. */
static int find_end(Stmts *st, int i, int to)
{
    int depth = 0;
    for (int k = i; k < to; k++) {
        if (is_opener(st->v[k])) depth++;
        else if (is_closer(st->v[k]) && --depth == 0) return k;
    }
    return -1;
}
/* Trouve le "else" du niveau courant entre then_idx et fi_idx (-1 s'il n'y en a pas). */
static int find_else(Stmts *st, int then_idx, int fi_idx)
{
    int depth = 0;
    for (int k = then_idx + 1; k < fi_idx; k++) {
        if (is_opener(st->v[k])) depth++;
        else if (is_closer(st->v[k])) depth--;
        else if (depth == 0 && !strcmp(st->v[k], "else")) return k;
    }
    return -1;
}

static int syntax_error(const char *near)
{
    fprintf(stderr, "ocsh: erreur de syntaxe près de « %s »\n", near);
    return last_status = 2;
}

/* Exécute les instructions st[from .. to-1].
 * Pour if/while/for : l'ARBRE n'existe pas, on lit directement les instructions
 * et on s'appelle récursivement sur le corps du bloc.
 *   if COND ; then A ; else B ; fi   -> COND est une commande : code 0 = vrai
 *   while COND ; do A ; done         -> on ré-exécute COND à chaque tour
 *   for x in a b c ; do A ; done     -> x prend chaque valeur */
static int exec_range(Stmts *st, int from, int to)
{
    int status = last_status;
    int i = from;
    while (i < to && !exit_requested && !interrupted) {
        const char *s = st->v[i];
        if (first_word_is(s, "if")) {
            int fi = find_end(st, i, to);
            if (fi < 0 || i + 1 >= fi || strcmp(st->v[i + 1], "then")) return syntax_error(s);
            int el = find_else(st, i + 1, fi);
            int cond = exec_statement(s + 2);            // la condition est une commande normale
            if (cond == 0)
                status = exec_range(st, i + 2, el >= 0 ? el : fi);   // branche "then"
            else if (el >= 0)
                status = exec_range(st, el + 1, fi);                  // branche "else"
            else
                status = 0;
            i = fi + 1;                                  // on continue après le fi
        } else if (first_word_is(s, "while")) {
            int done = find_end(st, i, to);
            if (done < 0 || i + 1 >= done || strcmp(st->v[i + 1], "do")) return syntax_error(s);
            while (!exit_requested && !interrupted && exec_statement(s + 5) == 0)   // condition ré-évaluée à chaque tour ; Ctrl+C l'arrête
                status = exec_range(st, i + 2, done);
            i = done + 1;
        } else if (first_word_is(s, "for")) {
            int done = find_end(st, i, to);
            if (done < 0 || i + 1 >= done || strcmp(st->v[i + 1], "do")) return syntax_error(s);
            char *e = expand(s + 3);                     // "x in a b c" avec variables remplacées
            const char *p = e;
            char *words[MAX_ARGS];
            int nw = 0;
            while (nw < MAX_ARGS) {                      // découpe en mots
                while (isspace((unsigned char)*p)) p++;
                if (!*p || *p == '<' || *p == '>') break;
                words[nw++] = parse_word(&p);
            }
            if (nw < 2 || strcmp(words[1], "in")) {      // forme attendue : for NOM in ...
                for (int k = 0; k < nw; k++) free(words[k]);
                free(e);
                return syntax_error(s);
            }
            for (int k = 2; k < nw && !exit_requested && !interrupted; k++) {   // Ctrl+C arrête la boucle
                var_set(words[0], words[k], 0);          // x = valeur courante
                status = exec_range(st, i + 2, done);    // exécute le corps
            }
            for (int k = 0; k < nw; k++) free(words[k]);
            free(e);
            i = done + 1;
        } else if (is_closer(s) || !strcmp(s, "then") || !strcmp(s, "else") || !strcmp(s, "do")) {
            return syntax_error(s);                      // mot-clé orphelin
        } else {
            status = exec_statement(s);                  // instruction ordinaire
            i++;
        }
        last_status = status;   // $? = code de la dernière commande/bloc (pas celui d'une condition qui a échoué)
    }
    last_status = status;
    return status;
}

/* Exécute un texte entier (script, ligne, contenu de $( )). */
int run_source(const char *src)
{
    Stmts st = {0};
    split_statements(src, &st, NULL);
    int status = exec_range(&st, 0, st.n);
    stmts_free(&st);
    return status;
}

/* Vrai si le texte est incomplet (guillemet ou bloc if/for/while pas fermé) :
 * dans ce cas le REPL lit une ligne de plus (prompt "...> "). */
int is_incomplete(const char *src)
{
    Stmts st = {0};
    int unterminated = 0, depth = 0;
    split_statements(src, &st, &unterminated);
    for (int i = 0; i < st.n; i++) {
        if (is_opener(st.v[i])) depth++;
        else if (is_closer(st.v[i])) depth--;
    }
    stmts_free(&st);
    return unterminated || depth > 0;
}
