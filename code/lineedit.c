/* lineedit.c : saisie au clavier touche par touche : flèches, Suppr, historique (jalon 5) */
#include "common.h"
#include "lineedit.h"
#include "globals.h"
#include "history.h"
#include <termios.h>  /* mode du terminal (lecture touche par touche) */

/* Compte les CARACTÈRES (pas les octets) de buf[from..to-1] : un accent UTF-8
 * occupe 2 octets mais 1 seule colonne à l'écran. Les octets de continuation
 * (de la forme 10xxxxxx) ne comptent pas. Sert à replacer le curseur. */
static int nb_cols(const char *buf, int from, int to)
{
    int n = 0;
    for (int i = from; i < to; i++)
        if (((unsigned char)buf[i] & 0xC0) != 0x80) n++;
    return n;
}

/* Lecture d'une ligne au clavier, touche par touche.
 * On désactive le mode "canonique" (ICANON) et l'écho du terminal pour recevoir
 * chaque touche tout de suite (nécessaire pour Tab et les flèches). ISIG reste
 * actif : Ctrl+C envoie toujours SIGINT. Renvoie NULL pour Ctrl+D (fin) ou
 * Ctrl+C (alors interrupted vaut 1). */
char *read_line(const char *prompt)
{
    struct termios orig, raw;
    tcgetattr(STDIN_FILENO, &orig);                       // sauvegarde les réglages du terminal
    raw = orig;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);            // plus de ligne entière, plus d'écho
    raw.c_cc[VMIN] = 1;                                   // read rend la main dès 1 caractère
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    char buf[MAX_LINE] = "", saved[MAX_LINE] = "";
    int len = 0, hpos = hist_n;                           // hpos : position dans l'historique
    int pos = 0;                                          // pos : position du curseur dans buf (0 = début, len = fin)
    char *result = NULL;
    for (;;) {
        printf("\r\x1b[2K%s%s", prompt, buf);             // efface la ligne et la redessine
        int back = nb_cols(buf, pos, len);                // combien de caractères entre le curseur et la fin ?
        if (back > 0) printf("\x1b[%dD", back);           // on ramène le curseur à sa place (ESC [ n D = n colonnes à gauche)
        fflush(stdout);
        unsigned char c;
        ssize_t r = read(STDIN_FILENO, &c, 1);            // lit UNE touche
        if (r < 0) {
            if (errno == EINTR && interrupted) { printf("^C\n"); break; }  // Ctrl+C
            if (errno == EINTR) continue;
            break;
        }
        if (r == 0) break;                                // fin d'entrée
        if (c == '\n') { putchar('\n'); result = xstrdup(buf); break; }    // Entrée
        if (c == 4) {                                     // Ctrl+D
            if (len == 0) { putchar('\n'); break; }       // ligne vide : fin du shell
            continue;
        }
        if (c == 127 || c == 8) {                          // Retour arrière : efface le caractère AVANT le curseur
            if (pos > 0) {
                int start = pos - 1;
                while (start > 0 && ((unsigned char)buf[start] & 0xC0) == 0x80) start--;   // recule jusqu'au début du caractère (accent = 2 octets)
                memmove(buf + start, buf + pos, (size_t)(len - pos + 1));                  // décale la fin de la ligne vers la gauche ('\0' compris)
                len -= pos - start;
                pos = start;
            }
        }
        else if (c == '\t') { complete(buf, &len); pos = len; }            // Tab (la complétion se fait en fin de ligne)
        else if (c == 27) {                                // Échap : début d'une flèche (ESC [ A)
            unsigned char s1 = 0, s2 = 0;
            if (read(STDIN_FILENO, &s1, 1) <= 0 || read(STDIN_FILENO, &s2, 1) <= 0) continue;
            if (s1 == '[' && s2 == 'D') {                  // flèche GAUCHE : curseur d'un caractère vers le début
                if (pos > 0) {
                    pos--;
                    while (pos > 0 && ((unsigned char)buf[pos] & 0xC0) == 0x80) pos--;   // saute les octets d'un accent
                }
            } else if (s1 == '[' && s2 == 'C') {           // flèche DROITE : curseur d'un caractère vers la fin
                if (pos < len) {
                    pos++;
                    while (pos < len && ((unsigned char)buf[pos] & 0xC0) == 0x80) pos++;
                }
            } else if (s1 == '[' && s2 == '3') {           // touche Suppr : ESC [ 3 ~ (on lit le '~' final)
                unsigned char tilde;
                if (read(STDIN_FILENO, &tilde, 1) > 0 && pos < len) {
                    int end = pos + 1;
                    while (end < len && ((unsigned char)buf[end] & 0xC0) == 0x80) end++;   // fin du caractère sous le curseur
                    memmove(buf + pos, buf + end, (size_t)(len - end + 1));                // efface-le
                    len -= end - pos;
                }
            } else if (s1 == '[' && s2 == 'A' && hpos > 0) {      // flèche haut : commande précédente
                if (hpos == hist_n) strcpy(saved, buf);    // garde ce qu'on tapait
                hpos--;
                strncpy(buf, hist[hpos], MAX_LINE - 1);
                buf[MAX_LINE - 1] = '\0';
                len = (int)strlen(buf);
                pos = len;                                 // curseur en fin de ligne
            } else if (s1 == '[' && s2 == 'B' && hpos < hist_n) {   // flèche bas : suivante
                hpos++;
                strncpy(buf, hpos == hist_n ? saved : hist[hpos], MAX_LINE - 1);
                buf[MAX_LINE - 1] = '\0';
                len = (int)strlen(buf);
                pos = len;                                 // curseur en fin de ligne
            }
        } else if (c >= 32 && len < MAX_LINE - 1) {       // caractère normal (accents UTF-8 inclus)
            memmove(buf + pos + 1, buf + pos, (size_t)(len - pos + 1));   // fait de la place au curseur ('\0' compris)
            buf[pos++] = (char)c;                          // insère le caractère, le curseur avance
            len++;
        }
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &orig);              // IMPORTANT : on rend le terminal normal
    return result;
}
