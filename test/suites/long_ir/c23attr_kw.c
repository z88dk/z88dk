/* Keyword spelling of the calling-convention modifiers; c23attr_at.c is the
 * same file in [[z88dk::...]] / __attribute__ spelling. The asm must match. */
extern int cal(int a, int b) __z88dk_callee;
extern int fst(int a) __z88dk_fastcall;
extern int lib(int a) __LIB__;
extern int sav(int a, int b) __z88dk_saveframe;
extern void noreturn_fn(void);
int use(int a)
{
    return cal(a, 2) + fst(a) + lib(a) + sav(a, 3);
}
