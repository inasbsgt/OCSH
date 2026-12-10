/* utils.c : OUTILS GÉNÉRAUX (mémoire et texte) */
#include "common.h"

/* Réserve de la mémoire ; si ça échoue on s'arrête (inutile de continuer). */
void *xmalloc(size_t n)
{
    void *p = malloc(n);                       // demande n octets au système
    if (!p) { perror("ocsh: malloc"); exit(1); } // plus de mémoire : on quitte
    return p;
}
/* Agrandit un bloc mémoire (même logique que xmalloc). */
void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n);
    if (!p) { perror("ocsh: realloc"); exit(1); }
    return p;
}
/* Copie une chaîne dans un nouveau bloc mémoire (à libérer avec free). */
char *xstrdup(const char *s)
{
    char *p = xmalloc(strlen(s) + 1);  // +1 pour le '\0' final
    strcpy(p, s);                      // copie la chaîne, '\0' compris
    return p;
}
/* Copie les n premiers caractères de s dans un nouveau bloc. */
char *slice(const char *s, size_t n)
{
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);   // copie n octets
    p[n] = '\0';       // on termine la chaîne nous-mêmes
    return p;
}
/* Ajoute n caractères à la fin d'un Buf (il s'agrandit si besoin). */
void buf_addn(Buf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {             // pas assez de place ?
        b->cap = (b->len + n + 1) * 2;         // on double (moins de realloc)
        b->s = xrealloc(b->s, b->cap);
    }
    memcpy(b->s + b->len, s, n);               // copie à la fin
    b->len += n;                               // nouvelle longueur
    b->s[b->len] = '\0';                       // toujours terminé par '\0'
}
void buf_add(Buf *b, const char *s) { buf_addn(b, s, strlen(s)); }
void buf_addc(Buf *b, char c) { buf_addn(b, &c, 1); }
/* Récupère le texte du Buf (le Buf devient vide). Jamais NULL. */
char *buf_take(Buf *b)
{
    char *r = b->s ? b->s : xstrdup("");
    b->s = NULL;
    b->len = b->cap = 0;
    return r;
}
