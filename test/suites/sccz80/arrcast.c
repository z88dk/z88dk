/* A cast to an incomplete array is a constraint violation.
   A complete array cast is a different hole and is not diagnosed here.
   Nine incomplete casts: four numeric, plus string casts at file scope,
   in a static local, and in aggregate elements. A pointer cast is silent. */

int x = (int[])0;

char *s = (char[])"x";

char *a[1] = { (char[])"x" };

struct P { char *s; };
struct P p = { (char[])"x" };

typedef int A[];
char *t = (A)"x";

char *ok = (char *)"x";

int complete(void)
{
    return (int[4])0;
}

int probe(void)
{
    int y = (int[])0;
    static char *ss = (char[])"x";

    return y + (int[])1 + (int[][2])2 + ss[0] + ok[0];
}
