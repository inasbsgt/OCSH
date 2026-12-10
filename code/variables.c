/* variables.c : variables du shell (jalon 4) */
#include "common.h"
#include "variables.h"
#include "executor.h"   /* is_assignment */

/* Une variable : un nom, une valeur, et un drapeau "exportée". */
typedef struct {
    char *name, *value;
    int exported;      // 1 : copiée dans l'environnement (visible des programmes lancés)
} Var;
static Var vars[MAX_VARS];
static int nvars = 0;

/* Cherche une variable par son nom (NULL si absente). */
static Var *var_find(const char *name)
{
    for (int i = 0; i < nvars; i++)
        if (!strcmp(vars[i].name, name))
            return &vars[i];
    return NULL;
}
/* Valeur d'une variable : table du shell, sinon environnement, sinon "". */
const char *var_get(const char *name)
{
    Var *v = var_find(name);
    if (v) return v->value;
    const char *env = getenv(name);    // ex. HOME, PATH viennent de l'environnement
    return env ? env : "";
}
/* Crée ou modifie une variable. exported = 1 pour la rendre visible aux programmes. */
void var_set(const char *name, const char *value, int exported)
{
    Var *v = var_find(name);
    if (!v) {                                    // nouvelle variable
        if (nvars >= MAX_VARS) { fprintf(stderr, "ocsh: trop de variables\n"); return; }
        v = &vars[nvars++];
        v->name = xstrdup(name);
        v->value = NULL;
        v->exported = 0;
    }
    free(v->value);                              // libère l'ancienne valeur
    v->value = xstrdup(value);
    if (exported) v->exported = 1;
    if (v->exported) setenv(name, value, 1);     // copie dans l'environnement (hérité par exec)
}
/* Builtin export :  export NOM=valeur   ou   export NOM  */
void var_export_words(Command *c)
{
    for (int i = 1; i < c->argc; i++) {
        char *eq = is_assignment(c->argv[i]);
        if (eq) {                                // NOM=valeur
            *eq = '\0';
            var_set(c->argv[i], eq + 1, 1);
        } else {                                 // NOM seul : on exporte la valeur actuelle
            var_set(c->argv[i], var_get(c->argv[i]), 1);
        }
    }
}
