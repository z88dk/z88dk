/* A target maps a bank to a far address at run time, so the address of a __banked variable is not a constant. */
extern __banked int table[4];
extern __banked struct { int a, b; } both;

int * __far n1 = &table[1];
int * __far n2[2] = { 0, &both.b };
struct { char c; int * __far p; } n3 = { 1, table };

void f(void)
{
    static int * __far n4 = table;
    int * __far fine = &table[1];
    int * __far list[2] = { table, &both.b };

    *n4 = *fine + *list[1];
}
