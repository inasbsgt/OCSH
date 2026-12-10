/* completion.c : complétion avec la touche Tab (jalon 5) */
#include "common.h"
#include "lineedit.h"
#include "builtins.h"
#include "alias.h"
#include <dirent.h>   /* opendir, readdir : lister un dossier (complétion) */
#include <sys/stat.h> /* stat, S_ISDIR */

/* Ajoute une proposition de complétion si elle commence par prefix. */
static void cand_add(char **cand, int *nc, const char *full, const char *prefix, const char *suffix)
{
    if (*nc >= MAX_CAND || strncmp(full, prefix, strlen(prefix)) != 0) return;
    Buf b = {0};
    buf_add(&b, full);
    buf_add(&b, suffix);
    cand[(*nc)++] = buf_take(&b);
}

/* Complétion : quand on appuie sur Tab, on regarde le dernier mot tapé.
 *   - premier mot  -> noms de nos commandes (builtins + alias)
 *   - sinon        -> fichiers/dossiers du dossier concerné
 * 1 seule proposition : on complète. Plusieurs : on complète le début commun,
 * et si rien n'avance, on affiche la liste. */
void complete(char *buf, int *len)
{
    int start = *len;
    while (start > 0 && buf[start - 1] != ' ') start--;   // début du dernier mot
    char *word = slice(buf + start, (size_t)(*len - start));
    int first = 1;                                        // est-ce le premier mot ?
    for (int i = 0; i < start; i++)
        if (buf[i] != ' ') first = 0;
    char *cand[MAX_CAND];
    int nc = 0;

    if (first && !strchr(word, '/')) {                    // commandes
        for (int i = 0; builtins[i]; i++) cand_add(cand, &nc, builtins[i], word, " ");
        for (size_t i = 0; i < n_aliases; i++) cand_add(cand, &nc, aliases[i][0], word, " ");
    }
    /* fichiers : on sépare "dossier/préfixe" au dernier '/' */
    char *slash = strrchr(word, '/');
    char *dir = slash ? slice(word, (size_t)(slash - word) + 1) : xstrdup("");  // "src/" ou ""
    const char *prefix = slash ? slash + 1 : word;
    if (!first || slash) {
        DIR *d = opendir(*dir ? dir : ".");
        if (d) {
            struct dirent *de;
            while ((de = readdir(d))) {                   // un tour par fichier du dossier
                if (de->d_name[0] == '.' && prefix[0] != '.') continue;   // fichiers cachés : seulement si demandés
                Buf full = {0};
                buf_add(&full, dir);
                buf_add(&full, de->d_name);
                struct stat sb;
                int isdir = stat(full.s, &sb) == 0 && S_ISDIR(sb.st_mode);
                char *name = buf_take(&full);
                if (!strncmp(de->d_name, prefix, strlen(prefix)))
                    cand_add(cand, &nc, name, name, isdir ? "/" : " ");   // dossier -> "/", fichier -> espace
                free(name);
            }
            closedir(d);
        }
    }
    if (nc == 1) {                                        // une seule proposition : on complète
        if (start + (int)strlen(cand[0]) < MAX_LINE) {
            strcpy(buf + start, cand[0]);
            *len = start + (int)strlen(cand[0]);
        }
    } else if (nc > 1) {                                  // plusieurs : début commun
        size_t common = strlen(cand[0]);
        for (int i = 1; i < nc; i++) {
            size_t k = 0;
            while (k < common && cand[i][k] == cand[0][k]) k++;
            common = k;
        }
        if (common > strlen(word) && start + (int)common < MAX_LINE) {
            memcpy(buf + start, cand[0], common);         // on avance jusqu'au début commun
            *len = start + (int)common;
            buf[*len] = '\0';
        } else {                                          // rien à avancer : on liste
            putchar('\n');
            for (int i = 0; i < nc; i++) printf("%s  ", cand[i]);
            putchar('\n');
        }
    }
    for (int i = 0; i < nc; i++) free(cand[i]);
    free(dir);
    free(word);
}
