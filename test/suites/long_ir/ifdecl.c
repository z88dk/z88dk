/* C2y selection-statement declarations (N3356): `if (int x = f(); x > 2)`, `if (int x = f())` and the
 * same for switch. The declared name is scoped to the whole statement, else branch included, and it
 * shadows an outer name. Locals declared afterwards must not overlap it (frame accounting).
 */
#include "test.h"

static int three(void) { return 3; }
static int zero(void) { return 0; }
static int calls;
static int counted(int v) { calls++; return v; }

struct pair { int a, b; };

int probe(void)
{
    if (int x = three(); x > 2) {
        switch (int y = x - 1; y) {
        case 2:
            return 1;
        default:
            return 0;
        }
    }
    return 0;
}

int else_sees(int n)
{
    if (int v = n * 2; v > 10)
        return v;
    else
        return -v;
}

int chain(int n)
{
    if (int a = n - 1; a > 5)
        return 100 + a;
    else if (int b = a * 2; b > 4)
        return 200 + b + a;
    else
        return 300 + a + b;
}

int simple_if(int n)
{
    if (int t = counted(n))
        return t + 1;
    return -1;
}

int shadow(int x)
{
    int r = 0, outer = x;
    if (int x = outer + 100; x > 0)
        r = x;
    return r * 100 + x;
}

int later_locals(int n)
{
    int before = n;
    if (int t = n + 1; t > 0) {
        int inner = t * 2;
        before += inner;
    }
    int after = 7;
    char buf[3];
    buf[0] = 1; buf[1] = 2; buf[2] = 3;
    return before * 100 + after + buf[1];
}

int sw_decl(int n)
{
    switch (int k = n % 4; k) {
    case 0:  return 10;
    case 1:  return 11 + k;
    default: return 20 + k;
    }
}

int sw_simple(int n)
{
    switch (int k = n & 3) {
    case 0:  return 1;
    case 3:  return 4;
    default: return 2;
    }
}

int in_loop(int n)
{
    int sum = 0;
    for (int i = 0; i < n; i++) {
        if (int sq = i * i; sq == 4)
            continue;
        else if (sq > 30)
            break;
        sum += i;
    }
    return sum;
}

int with_struct(int n)
{
    if (struct pair p = { n, n + 1 }; p.b > p.a)
        return p.a + p.b;
    return 0;
}

static void test_ifdecl(void)
{
    assertEqual(probe(), 1);
    assertEqual(else_sees(7), 14);
    assertEqual(else_sees(2), -4);
    assertEqual(chain(10), 109);
    assertEqual(chain(4), 209);
    assertEqual(chain(1), 300);
    calls = 0;
    assertEqual(simple_if(5), 6);
    assertEqual(calls, 1);
    assertEqual(simple_if(0), -1);
    assertEqual(shadow(5), 10505);
    assertEqual(later_locals(3), 1109);
    assertEqual(sw_decl(8), 10);
    assertEqual(sw_decl(5), 12);
    assertEqual(sw_decl(7), 23);
    assertEqual(sw_simple(4), 1);
    assertEqual(sw_simple(7), 4);
    assertEqual(sw_simple(5), 2);
    assertEqual(in_loop(10), 1 + 3 + 4 + 5);
    assertEqual(with_struct(4), 9);
    assertEqual(zero(), 0);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("declarations in if and switch headers");
    suite_add_test(test_ifdecl);
    return suite_run();
}
