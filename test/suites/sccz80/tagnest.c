/* A nested bare forward hides the parameter tag. The new tag is incomplete. */

static int nest_bare(struct KN { int a; } *p)
{
    {
        struct KN;
        struct KN local;

        local.a = 1;
        (void)p;
        (void)local;
    }
    return 0;
}
