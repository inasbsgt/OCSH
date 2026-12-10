/* lineedit.h : saisie au clavier (flèches, Suppr, Tab) et complétion. */
#ifndef OCSH_LINEEDIT_H
#define OCSH_LINEEDIT_H

void complete(char *buf, int *len);   /* completion.c */
char *read_line(const char *prompt);  /* lineedit.c   */

#endif
