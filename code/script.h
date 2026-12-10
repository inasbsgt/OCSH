/* script.h : découpage en instructions et blocs if / for / while. */
#ifndef OCSH_SCRIPT_H
#define OCSH_SCRIPT_H

int run_source(const char *src);
int is_incomplete(const char *src);

#endif
