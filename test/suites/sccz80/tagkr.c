/* A K&R declaration-list tag belongs to the outermost body block. */

kr_redef(p)
struct KR { int a; } *p;
{
    struct KR { int a; int b; } q;

    (void)p;
    (void)q;
}
