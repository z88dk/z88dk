/* zsdcc folded x - (a - C1) + C2 into x + (C2 - C1) + a. searchLitOp
   found the literal operation below the right operand of a '-', and the
   rewrite lost the sign of everything under it. The same happened for
   y + (a - C1) - C2, which swapped the operands of the outer sum. */
#include <stdio.h>
#include <stdlib.h>

volatile unsigned int v = 0x40, y = 1000, w = 7;

unsigned int  f1(unsigned int x)                   { return x - (v - 0x18); }
unsigned int  f2(unsigned int x)                   { return x - (v - 0x18) + 4; }
int           f3(int x, int a)                     { return x - (a - 100) + 1; }
unsigned char f4(unsigned char x, unsigned char a) { return x - (a - 24) + 4; }
unsigned int  f5(unsigned int x)                   { return x - (v + 0x18) + 4; }
unsigned int  f6(unsigned int x)                   { return x + 4 - (v - 0x18); }

unsigned int g1(void) { return y + (v - 5) - 3; }
unsigned int g2(void) { return (v - 5) + y - 3; }
unsigned int g3(void) { return y - (v - 5) - 3; }
unsigned int g4(void) { return y - (5 - v) + 3; }
unsigned int g5(void) { return y - (v + 5) - 3; }
unsigned int g6(void) { return (y - (v + 5)) - (w - 2) + 9; }
unsigned int g7(void) { return (v + 5) - y + 3; }
unsigned int g8(void) { return y + (w - (v - 5)) + 2; }
unsigned int g9(void) { return y - ((v + 5) - w) - 3; }

static int bad;

static void check(const char *what, unsigned int got, unsigned int want)
{
    if (got != want) {
        printf("%s got %u want %u\n", what, got, want);
        bad++;
    }
}

int main(void)
{
    check("f1", f1(200), 160);
    check("f2", f2(200), 164);
    check("f3", (unsigned int)f3(200, 150), 151);
    check("f4", f4(200, 64), 164);
    check("f5", f5(200), 116);
    check("f6", f6(200), 164);
    check("g1", g1(), 1056);
    check("g2", g2(), 1056);
    check("g3", g3(), 938);
    check("g4", g4(), 1062);
    check("g5", g5(), 928);
    check("g6", g6(), 935);
    check("g7", g7(), (unsigned int)(69 - 1000 + 3));
    check("g8", g8(), 950);
    check("g9", g9(), 935);
    if (bad)
        exit(1);
    puts("ASTFOLD_OK");
    return 0;
}
