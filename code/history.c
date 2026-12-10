/* history.c : historique (jalon 5) */
#include "common.h"
#include "history.h"
#include "variables.h"

char *hist[MAX_HIST];   // les commandes déjà tapées
int hist_n = 0;         // combien il y en a

void history_add(const char *line)
{
    if (!*line) return;                                  // ligne vide : ignorée
    if (hist_n && !strcmp(hist[hist_n - 1], line)) return;   // même que la précédente : ignorée
    if (hist_n == MAX_HIST) {                            // plein : on oublie la plus ancienne
        free(hist[0]);
        memmove(hist, hist + 1, (MAX_HIST - 1) * sizeof hist[0]);
        hist_n--;
    }
    hist[hist_n++] = xstrdup(line);
}
void history_print(void)                                 // builtin "past"
{
    for (int i = 0; i < hist_n; i++)
        printf("%4d  %s\n", i + 1, hist[i]);
}
/* Chemin d'un fichier dans $HOME (renvoie NULL si HOME est vide). Libérer avec free. */
char *home_file(const char *name)
{
    const char *home = var_get("HOME");
    if (!*home) return NULL;
    Buf b = {0};
    buf_add(&b, home);
    buf_addc(&b, '/');
    buf_add(&b, name);
    return buf_take(&b);
}
void history_load(void)                                  // relit ~/.ocsh_history
{
    char *path = home_file(".ocsh_history");
    FILE *f = path ? fopen(path, "r") : NULL;
    if (f) {
        char *line = NULL;
        size_t cap = 0;
        ssize_t r;
        while ((r = getline(&line, &cap, f)) > 0) {      // getline alloue la ligne pour nous
            if (line[r - 1] == '\n') line[r - 1] = '\0';
            history_add(line);
        }
        free(line);
        fclose(f);
    }
    free(path);
}
void history_save(void)                                  // sauvegarde dans ~/.ocsh_history
{
    char *path = home_file(".ocsh_history");
    FILE *f = path ? fopen(path, "w") : NULL;
    if (f) {
        for (int i = 0; i < hist_n; i++)
            fprintf(f, "%s\n", hist[i]);
        fclose(f);
    }
    free(path);
}
