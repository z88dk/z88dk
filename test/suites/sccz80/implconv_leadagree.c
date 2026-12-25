/* Agreeing leading __FASTCALL__ __LIB__ prototypes, as in sp1.h.
   A repeated extern and a matching definition write no convention warning. */

struct sp1_ss;

extern void __FASTCALL__ __LIB__ sp1_DeleteSpr(struct sp1_ss *s);
extern void __FASTCALL__ __LIB__ sp1_DeleteSpr(struct sp1_ss *s);

void __FASTCALL__ __LIB__ sp1_DeleteSpr(struct sp1_ss *s)
{
    (void)s;
}

int main(void)
{
    return 0;
}
