#include "test.h"

/* long double is double. Both specifier orders are the same type.
   The L suffix was already a double constant. Values are folded to
   int so the lock does not need the float library. */

static long double g;
static double long h;
static long double longitude;
static double long integer;
static long double shorter;
static long double const cobj;
static long double arr[2];
static long double typeof;
static int folded_ld = (int)(long double)1.5;
static int folded_dl = (int)(double long)1.5L;

long double id(long double v);
double long jd(double long v);

void test_longdouble(void)
{
    long double x;
    double long y;

    Assert(sizeof(long double) == sizeof(double), "sizeof long double");
    Assert(sizeof(double long) == sizeof(double), "sizeof double long");
    Assert(sizeof(x) == sizeof(double), "sizeof object");
    Assert(sizeof(y) == sizeof(double), "sizeof double long object");
    Assert(sizeof(g) == sizeof(double), "sizeof file-scope long double");
    Assert(sizeof(h) == sizeof(double), "sizeof file-scope double long");
    Assert(sizeof(longitude) == sizeof(double), "name longitude");
    Assert(sizeof(integer) == sizeof(double), "name integer");
    Assert(sizeof(shorter) == sizeof(double), "name shorter");
    Assert(sizeof(cobj) == sizeof(double), "const long double");
    Assert(sizeof(arr) == 2 * sizeof(double), "long double array");
    Assert(sizeof(typeof) == sizeof(double), "name typeof");
    Assert(sizeof(id(g)) == sizeof(double), "long double parameter");
    Assert(sizeof(jd(h)) == sizeof(double), "double long parameter");
    Assert(sizeof((long double)1.5) == sizeof(double), "sizeof cast expression");
    Assert(sizeof((double long)1.5L) == sizeof(double), "sizeof double long cast");
    Assert(folded_ld == 1, "cast (long double)1.5 folds like double");
    Assert(folded_dl == 1, "cast (double long)1.5L folds like double");
}

int suite_longdouble(void)
{
    suite_setup("long double");
    suite_add_test(test_longdouble);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_longdouble());
}
