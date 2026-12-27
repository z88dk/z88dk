/*********************************************************************
 *
 *      Some routines just dumped here by djm..can't be bothered to
 *      find proper place for them!
 *
 *********************************************************************
 */

#include "ccdefs.h"

/* Generic change suffix routine */

void changesuffix(char *name, size_t cap, const char *suffix)
{
    size_t len;
    size_t j;

    if (cap == 0)
        return;
    len = strlen(name);
    if (len >= cap) {
        fprintf(stderr, "File name is too long\n");
        exit(1);
    }
    j = len;
    while (j && name[j - 1] != '.')
        j--;

    if (j) {
        name[j - 1] = '\0';
        len = j - 1;
    }
    if (suffix == NULL)
        suffix = "";
    if (len + strlen(suffix) >= cap) {
        fprintf(stderr, "File name is too long\n");
        exit(1);
    }
    memcpy(name + len, suffix, strlen(suffix) + 1);
}

/* These arrays hold the types and flags of pushed operands. */

Type *stkptr[100], *laststk;
int stkcount;
char flgstk[100];

/* Set up the stack references... */

void initstack(void)
{
    stkcount = 0;
    laststk = 0;
}

/* Retrieve last item on the stack */

Type* retrstk(char* flags)
{
    Type* ptr;
    if (!stkcount)
        return (laststk = NULL);
    ptr = laststk = stkptr[--stkcount];
    *flags = flgstk[stkcount];

    return (ptr);
}

/* Parser-side push tracker. The AST walker maintains its own stack
   model from the AST, so this only counts pushes. */
int addstk(LVALUE* lval)
{
    (void)lval;
    return (stkcount++);
}

const char *get_section_name(const char *namespace, const char *section)
{
    static char   buf[LINEMAX+1];

    if ( namespace == NULL ) 
        return section;

    snprintf(buf,sizeof(buf),"%s_%s",namespace, section);

    return buf;
}
