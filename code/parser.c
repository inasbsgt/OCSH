/* parser.c : analyse d'une commande simple (mots + redirections) et découpage sur "->" */
#include "common.h"
#include "command.h"

/* Lit UN mot à partir de *pp, enlève les guillemets, et avance *pp.
 * Le mot s'arrête à un espace ou à < > (hors guillemets).
 *   'a b'  -> a b     "a b" -> a b     a\ b -> a b      */
char *parse_word(const char **pp)
{
    const char *p = *pp;   // position de lecture
    Buf w = {0};           // le mot en construction
    char q = 0;            // guillemet ouvert : 0 aucun, ' ou "
    while (*p) {
        char c = *p;
        if (q == '\'') {                       // dans '...' : tout est littéral
            if (c == '\'') q = 0; else buf_addc(&w, c);
            p++;
        } else if (q == '"') {                 // dans "..." : seul \ est spécial
            if (c == '"') q = 0;
            else if (c == '\\' && p[1]) { p++; buf_addc(&w, *p); }  // \x -> x
            else buf_addc(&w, c);
            p++;
        } else {                               // hors guillemets
            if (isspace((unsigned char)c) || c == '<' || c == '>')
                break;                         // fin du mot
            if (c == '\'' || c == '"') q = c;  // ouvre un guillemet (non copié)
            else if (c == '\\' && p[1]) { p++; buf_addc(&w, *p); }
            else buf_addc(&w, c);
            p++;
        }
    }
    *pp = p;
    return buf_take(&w);
}

/* Transforme le texte d'UNE commande ("say hi > f.txt") en structure Command.
 * Renvoie 0 si OK, -1 si erreur de syntaxe (message déjà affiché). */
int parse_command(const char *seg, Command *c)
{
    const char *p = seg;
    while (1) {
        while (isspace((unsigned char)*p)) p++;   // saute les espaces
        if (!*p) break;                           // fin du texte
        if (*p == '<' || *p == '>') {             // [BLOC] une redirection
            Redir r;
            if (*p == '<') { r.target = 0; r.mode = 0; p++; }              // <  : entrée
            else if (p[1] == '>') { r.target = 1; r.mode = 2; p += 2; }    // >> : ajout
            else { r.target = 1; r.mode = 1; p++; }                        // >  : écrase
            while (isspace((unsigned char)*p)) p++;   // espaces avant le nom du fichier
            if (!*p || *p == '<' || *p == '>') {      // pas de fichier après l'opérateur
                fprintf(stderr, "ocsh: erreur de syntaxe : nom de fichier attendu\n");
                return -1;
            }
            r.file = parse_word(&p);                  // lit le nom du fichier
            if (c->nredir >= MAX_REDIR) { fprintf(stderr, "ocsh: trop de redirections\n"); return -1; }
            c->redirs[c->nredir++] = r;
        } else {                                  // [BLOC] un mot normal
            if (c->argc >= MAX_ARGS) { fprintf(stderr, "ocsh: trop d'arguments\n"); return -1; }
            c->argv[c->argc++] = parse_word(&p);
        }
    }
    c->argv[c->argc] = NULL;   // execvp exige un tableau terminé par NULL
    return 0;
}

/* Libère la mémoire d'une Command. */
void free_command(Command *c)
{
    for (int i = 0; i < c->argc; i++) free(c->argv[i]);
    for (int i = 0; i < c->nredir; i++) free(c->redirs[i].file);
}

/* Coupe le texte s sur chaque "->" (hors guillemets). On modifie s sur place :
 * chaque "->" est remplacé par '\0', et segs[i] pointe sur le début de la case i.
 * Renvoie le nombre de cases (ou -1 si trop de commandes). */
int split_pipeline(char *s, char **segs, int max)
{
    int n = 0;
    char q = 0;
    segs[n++] = s;                                // la 1re case commence au début
    for (char *p = s; *p; p++) {
        if (q) { if (*p == q) q = 0; continue; }  // dans des guillemets : on ignore
        if (*p == '\'' || *p == '"') { q = *p; continue; }
        if (*p == '\\' && p[1]) { p++; continue; }// caractère échappé : on saute
        if (p[0] == '-' && p[1] == '>') {         // trouvé le symbole ->
            if (n >= max) return -1;              // trop de commandes
            *p = '\0';                            // termine la case précédente
            segs[n++] = p + 2;                    // la suivante commence après "->"
            p++;                                  // saute le '>'
        }
    }
    return n;
}
