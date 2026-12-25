/* The parameter tag and the outermost body block are one scope. */

void outer_redef(struct FD { int a; } *p)
{
    struct FD { int a; int b; } q;

    (void)p;
    (void)q;
}
