/* history.h : historique des commandes (mémoire + fichier ~/.ocsh_history). */
#ifndef OCSH_HISTORY_H
#define OCSH_HISTORY_H

extern char *hist[];
extern int hist_n;

void history_add(const char *line);
void history_print(void);
char *home_file(const char *name);
void history_load(void);
void history_save(void);

#endif
