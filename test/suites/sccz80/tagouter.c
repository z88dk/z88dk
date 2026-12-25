/* The parameter tag and the outermost body block are one scope.
   A second definition here is a redefinition, not a nested tag. */

void outer_redef(struct FD { int a; } *p)
{
    struct FD { int a; int b; } q;

    (void)p;
    (void)q;
}
