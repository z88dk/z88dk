/* An enum object is an ordinary object: it lives in writable storage and can be assigned. A
   const enum object is const. */
enum E { A, B, C };

enum E g_zero;
enum E g_init = B;
static enum E s_init = C;
const enum E c_init = A;
enum E arr[2] = { B, C };

void f(void)
{
    g_zero = C;
    g_init = A;
    s_init = B;
    arr[1] = A;
}
