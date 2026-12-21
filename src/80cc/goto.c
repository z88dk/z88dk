/*
 *      The scheme is:
 *
 *      1. If label defined and we hit goto, adjust stack and jump
 *         directly to label
 *      2. If label not defined keep in goto queue
 *      3. If we hit a label and it has been previously goto'd to, we
 *         will scan through the goto table looking for ptrs to our
 *         label, if we find any which have the same sp as us, then dump
 *         that label and invalidate entry (ptr=0)
 *      4. If the stack is uneven, keep in queue and deal with at function
 *         end
 *      5. Literal labels are used for goto labels i.e. getlabel()
 *      6. All gotos are kept in global variable space
 *      7. We endeavour to wipe all trace of goto labels from
 *         global symbol table on exit
 */

#include "ccdefs.h"


static int AddGoto(SYMBOL*);
static void ChaseGoto(SYMBOL* ptr);
static GOTO_TAB* SearchGoto(SYMBOL* ptr);
static SYMBOL* findgoto(char*);
static SYMBOL* addgotosym(char*);

/*
 * Some nice variables for us!
 */

GOTO_TAB* gotoq;
static int gotocnt = 0;

/* Is there a real token left on the CURRENT line at/after lptr?
   dolabel's `:` probe uses this to stay inside one line — see the
   comment there. Whitespace-only (or exhausted) means no. */
static int more_on_this_line(void)
{
    for (int i = lptr; line[i]; i++)
        if (line[i] != ' ' && line[i] != '\t')
            return 1;
    return 0;
}

/*
 *      Endeavour to find a label for a goto statement
 *
 *      We chase up the goto stack adjust queue after leaving function
 */

Node *dolabel(void)
{
    int savelptr;
    char sname[NAMESIZE];
    SYMBOL* ptr;
    blanks();
    savelptr = lptr;
    if (symname(sname)) {

        /* The `:` probe must not cross a line boundary. cmatch() calls
           blanks(), which REFILLS line[] with the next line once the
           identifier ends the current one — and then `lptr = savelptr`
           below restores an index from the OLD line into the NEW line's
           buffer, dropping the parser mid-token further down it. That is
           why a call statement whose `(` starts a new line failed:

               printf
               ( "…", item );

           `printf` ends line N, the probe pulled in line N+1, and the
           restore left the cursor at line N's offset inside it — lexing
           phantom identifiers out of a later `return` ("n", "rn",
           "turn", …) or erroring with "Invalid expression".

           sccz80 reads the `:` with a bare gch(), which never refills, so
           its backtrack is always within one line. Keep that invariant by
           bailing before cmatch when nothing is left on this line — the
           restore below is then provably safe. A label split across lines
           (`foo` newline `:`) is not recognised, which is also what
           sccz80 does. */
        if (more_on_this_line() && cmatch(':')) {

            if ((ptr = findgoto(sname)) && ptr->ident == ID_GOTOLABEL) {
                /* KIND_PTR is the mark stored once the label is defined.
                   A goto that has not reached it is still KIND_NONE. */
                if (ptr->type == KIND_PTR) {
                    errorfmt("Label '%s' is already defined", 1, sname);
                    return NULL;
                }
                /* Label already goto'd, find some others with same stack. */
                debug(DBG_GOTO, "Starting chase %s\n", sname);
                ChaseGoto(ptr);
                ptr->type = KIND_PTR;
            } else {
                ptr = addgotosym(sname);
                ptr->type = KIND_PTR;
            }
            debug(DBG_GOTO, "Adding label %s\n", sname);
            snprintf(pending_loop_name, LOOPNAMES, "|%s|", sname);   /* names the loop that follows, if any */
            return ast_label(ptr->size, NULL);
        }
    }
    lptr = savelptr;
    return NULL;
}

/*
 * dogoto, parse goto, this is where things can go completely wrong!
 */

Node *dogoto(void)
{
    SYMBOL* ptr;
    char sname[NAMESIZE];
    /*
 *      Should find symbol, and if a goto expr obtain the level from
 *      ptr->size, and modify the stack accordingly..
 */
    if (symname(sname) == 0)
        illname(sname);
    debug(DBG_GOTO, "goto is -->%s<--\n", sname);
    if ((ptr = findgoto(sname)) && ptr->ident == ID_GOTOLABEL) {
        if (ptr->type != KIND_PTR) {
            debug(DBG_GOTO, "Sym found but still on goto\n");
            /* Forward goto: add to queue so goto_cleanup can detect
               unresolved labels at function end. */
            AddGoto(ptr);
        }
    } else {
        ptr = addgotosym(sname);
        debug(DBG_GOTO, "Adding symbol to table\n");
        AddGoto(ptr);
    }
    /* AST_JUMP references the canonical label id (set at
       addgotosym() time); walker emits postlabel/gen_jp_label. */
    return ast_jump(ptr->size, NULL);
}

SYMBOL* addgotosym(char* sname)
{
    char sname2[NAMESIZE * 3];
    SYMBOL *s;
    snprintf(sname2,sizeof(sname2),"00goto_%s_%s",currfn->name,sname);
    s = addglb(sname2, type_void, ID_GOTOLABEL, 0, 0, 0);
    /* Reserve a canonical label id at creation. Both forward gotos
       (which call addgotosym before the label is defined) and the
       eventual dolabel() see the same id via ptr->size. */
    s->size = getlabel();
    return s;
}

SYMBOL* findgoto(char* sname)
{
    char sname2[NAMESIZE * 3];
    snprintf(sname2,sizeof(sname2),"00goto_%s_%s",currfn->name,sname);
    return (findglb(sname2));
}

/*
 *      Add an entry into the goto chain
 */

int AddGoto(SYMBOL* ptr)
{
    GOTO_TAB* gptr;
    int gqptr = 0; /* Pointer int goto queue */

    debug(DBG_GOTO, "Adding goto label: %s\n", ptr->name);
    if (ptr->more)
        gqptr = ptr->more;
    if ((gptr = SearchGoto(ptr)))
        return (gptr->label);
    if (++gotocnt > NUMGOTO)
        errorfmt("Maximum number of gotos reached (%d)", 1, NUMGOTO);
    gptr = gotoq + gotocnt; /* Ref for our label */
    gptr->next = gqptr; /* store next in chain */
    ptr->more = gotocnt; /* Make us first */
    gptr->sym = ptr; /* What label do we reference */
    gptr->lineno = lineno;
    gptr->label = getlabel();
    return (gptr->label);
}

/*
 *      Chase up the gotoqueue looking for previous gotos that
 *      match our symbol, check to stack to see if same, and if
 *      so dump a label here - saves a jp followed by a jump
 */

void ChaseGoto(SYMBOL* ptr)
{
    GOTO_TAB* gptr;
    int i;

    if (gotocnt == 0)
        return; /* No gotos */

    gptr = gotoq + 1;
    for (i = 0; i < gotocnt; i++) {
        debug(DBG_GOTO, "Chasing %s # %d\n", ptr->name, i);
        if (gptr->sym == ptr) {
            debug(DBG_GOTO, "Matched #%d \n", i);
            gptr->sym = NULL;
        }
        gptr++;
    }
}

/*
 *      Clean up the goto tree, called at the end of a function
 *      Should remedy all stack problems etc(!)
 */

void goto_cleanup(void)
{
    int i;
    GOTO_TAB* gptr;

    if (gotocnt == 0)
        return;

    gptr = gotoq + 1;
    for (i = 0; i < gotocnt; i++) {
        if (gptr->sym) {
            debug(DBG_GOTO, "Cleaning %s #%d jp to i_%d\n", gptr->sym->name, i, gptr->sym->size);
            if (gptr->sym->size == 0 ) {
                errorfmt("Unknown label: %s", 1, gptr->sym->name);
            }
        }
        gptr++;
    }
    /* Wipe out reference to our goto labels in symbol table */
    gotocnt = 0;
}

/*
 *      Search Through Goto table, matching entries which look like
 *      ours, if one does, then return a ptr to the entry - saves 
 *      having duplicate identical jumps to a label
 */

GOTO_TAB* SearchGoto(SYMBOL* ptr)
{
    int i;
    GOTO_TAB* gptr;

    if (gotocnt == 0)
        return (0);

    gptr = gotoq + 1;
    for (i = 0; i < gotocnt; i++) {
        if (gptr->sym == ptr)
            return (gptr);
        gptr++;
    }
    return (0);
}
