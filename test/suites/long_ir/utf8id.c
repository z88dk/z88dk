/* Non-ASCII (UTF-8) identifiers, C99 and C23. The assembler takes ASCII names only, so the
   compiler writes each byte from 0x80 up as _xHH in labels; the Makefile checks that the
   assembly output holds no byte above 0x7f. */
#include <string.h>
#include "test.h"

#define größe 3
#define ADD(ä, ö) ((ä) + (ö))
#define STR(x) #x

struct Größe { int breite; int höhe; };
enum Farbe { rot_é = 1, grün = 2 };
typedef int ganzzahl;

int zähler = 5;
static int übrig = 7;
static const int δ = 11;

int café(int x) { return x + zähler; }
static int naïve(struct Größe *g) { return g->breite * g->höhe + übrig; }
static ganzzahl dreifach(ganzzahl a) { return a * größe; }
const char *der_name(void) { return __func__; }
const char *café_name(void) { return __func__; }

static void test_utf8id(void)
{
    struct Größe g = { 3, 4 };
    int Δ = café(1);
    int e = 0;
    ganzzahl x = ADD(1, 2);

    Assert(Δ == 6, "function and global");
    Assert(naïve(&g) == 19, "struct tag, members, static function and variable");
    Assert(δ == 11, "static const");
    Assert(dreifach(x) == 9, "macro name, typedef, parameter");
    Assert(grün + rot_é == 3, "enum constants");
    Assert(strcmp(der_name(), "der_name") == 0, "__func__, ASCII");
    Assert(strcmp(café_name(), "café_name") == 0, "__func__ gives the name as written");
    Assert(strcmp(STR(größe), "größe") == 0, "stringified name");
    Assert(strlen("café ü") == 8, "a string literal is left alone");
    goto ende;
    e = 1;
ende:
    Assert(e == 0, "label");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("UTF-8 identifiers");
    suite_add_test(test_utf8id);
    return suite_run();
}
