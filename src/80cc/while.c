/*
 *      Small C+ Compiler
 *
 *      Couple of routines for while statements
 *
 *      $Id: while.c,v 1.2 2004-03-26 22:06:09 denniz Exp $
 */

#include "ccdefs.h"

void addwhile(WHILE_TAB* ptr)
{
    wqptr->loop = ptr->loop = getlabel(); /* and looping label */
    wqptr->exit = ptr->exit = getlabel(); /* and exit label */
    if (wqptr >= WQMAX) {
        errorfmt("Too many active whiles", 1 );
        return;
    }
    wqptr->loop_symptr = locptr;
    strcpy(wqptr->name, loop_name_next);
    loop_name_next[0] = 0;
    ++wqptr;
}

void delwhile(void)
{
    if (wqptr > wqueue)
        --wqptr;
}


WHILE_TAB *readwhile(WHILE_TAB *ptr)
{
    if (ptr <= wqueue) {
        errorfmt("Out of context", 0);
        return 0;
    } else
        return (ptr - 1);
}
