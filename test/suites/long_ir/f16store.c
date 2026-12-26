/* Numbers stored in a _Float16: the element of an array (first, constant and variable
   index, 2D, through a pointer), and a member of a struct. An int or a float has to be
   converted, once. Many of these stored 0. */
#include "test.h"

#define H _Float16
struct F { H f; unsigned char z; H h; H v[3]; } sf, *pf = &sf;
H ha[4], h2[2][3], *hp = ha, gh = 1.5;
float fa[3], g = 2.5;
int i100 = 100, one = 1, ia[2];
unsigned char c50 = 50;

static int t10(H x) { return (int)(x * (H)10); }

static void test_arrays(void)
{
    H loc[3];

    ha[0] = i100; ha[1] = i100; ha[one + 1] = c50; *(ha + 3) = 3;
    Assert(t10(ha[0]) == 1000 && t10(ha[1]) == 1000, "constant index");
    Assert(t10(ha[2]) == 500 && t10(ha[3]) == 30, "variable index");
    hp[0] = c50; hp[1] = 7; hp[one + 1] = i100; *(hp + 3) = c50;
    Assert(t10(hp[0]) == 500 && t10(hp[1]) == 70 && t10(hp[2]) == 1000 && t10(hp[3]) == 500, "pointer");
    h2[0][0] = i100; h2[0][1] = c50; h2[1][2] = i100; h2[one][1] = c50;
    Assert(t10(h2[0][0]) == 1000 && t10(h2[0][1]) == 500, "2D, first row");
    Assert(t10(h2[1][2]) == 1000 && t10(h2[1][1]) == 500, "2D, second row");
    loc[0] = i100; loc[1] = c50; loc[one + 1] = i100;
    Assert(t10(loc[0]) == 1000 && t10(loc[1]) == 500 && t10(loc[2]) == 1000, "local");
}

static void test_members(void)
{
    sf.z = 9;
    sf.f = i100; sf.h = c50; sf.v[0] = i100; sf.v[1] = c50; pf->v[one + 1] = 5;
    Assert(t10(sf.f) == 1000 && t10(sf.h) == 500, "members");
    Assert(t10(sf.v[0]) == 1000 && t10(sf.v[1]) == 500 && t10(sf.v[2]) == 50, "member array");
    pf->f = c50; pf->h = i100;
    Assert(t10(sf.f) == 500 && t10(sf.h) == 1000 && sf.z == 9, "through a pointer");
}

static void test_mixed(void)
{
    ha[0] = g; ha[1] = g; ha[one + 1] = g; sf.f = g; sf.h = 1.25;
    Assert(t10(ha[0]) == 25 && t10(ha[1]) == 25 && t10(ha[2]) == 25, "float to half");
    Assert(t10(sf.f) == 25 && t10(sf.h) == 12, "float to a member");
    fa[0] = gh; fa[1] = gh; fa[one + 1] = gh;
    Assert(fa[0] == 1.5 && fa[1] == 1.5 && fa[2] == 1.5, "half to float");
    ia[0] = gh * (H)4; ia[1] = gh * (H)2;
    Assert(ia[0] == 6 && ia[1] == 3, "half to int");
    sf.f = 1.5; sf.f++; sf.f += i100; ha[1] = 1; ha[1] += c50;
    Assert(t10(sf.f) == 1025 && t10(ha[1]) == 510, "updates");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("Stores to _Float16");
    suite_add_test(test_arrays);
    suite_add_test(test_members);
    suite_add_test(test_mixed);
    return suite_run();
}
