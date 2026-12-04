[[z88dk::callee]] extern int cal(int a, int b);
extern int fst(int a) [[z88dk::fastcall]];
extern int lib(int a) __attribute__((scc_lib));
[[z88dk::saveframe]] extern int sav(int a, int b);
[[noreturn]] extern void noreturn_fn(void);
int use(int a)
{
    return cal(a, 2) + fst(a) + lib(a) + sav(a, 3);
}
