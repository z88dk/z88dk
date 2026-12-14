/*
 *      Small C+ Compiler
 *
 *      Couple of routines for while statements
 *
 *      $Id: while.c,v 1.2 2004-03-26 22:06:09 denniz Exp $
 */

#include "ccdefs.h"

/* Labels parsed for this statement. while, do, for, and switch take them.
   Any other statement drops the list on entry. */
static SYMBOL *pending_names;

void add_loop_name(SYMBOL *sym)
{
    sym->name_link = pending_names;
    pending_names = sym;
}

void clear_loop_names(void)
{
    pending_names = NULL;
}

void addwhile(WHILE_TAB* ptr)
{
    /* WQMAX is the last slot. Reject it before the write. */
    if (wqptr >= WQMAX) {
        errorfmt("Too many active whiles", 1);
        return;
    }
    wqptr->sp = ptr->sp = Zsp; /* record stk ptr */
    wqptr->loop = ptr->loop = getlabel(); /* and looping label */
    wqptr->exit = ptr->exit = getlabel(); /* and exit label */
    wqptr->crit = ptr->crit = gen_critical_marks();
    wqptr->names = ptr->names = pending_names;
    pending_names = NULL;
    ++wqptr;
}

void delwhile(void)
{
    if (wqptr > wqueue) {
        --wqptr;
        wqptr->names = NULL;
    }
}

/* The active entry named by sym, or 0. A miss is not "Out of context". */
WHILE_TAB *find_loop_name(SYMBOL *sym)
{
    WHILE_TAB *ptr;
    SYMBOL *name;

    if (sym == NULL)
        return 0;
    ptr = wqptr;
    while (ptr > wqueue) {
        --ptr;
        for (name = ptr->names; name != NULL; name = name->name_link) {
            if (name == sym)
                return ptr;
        }
    }
    return 0;
}


WHILE_TAB *readwhile(WHILE_TAB *ptr)
{
    if (ptr <= wqueue) {
        errorfmt("Out of context", 0);
        return 0;
    } else
        return (ptr - 1);
}
