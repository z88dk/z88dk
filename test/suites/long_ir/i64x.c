/* A 64-bit multiply, divide or modulo takes its left operand in __i64_extra and the right in the
   accumulator (l_80cc_i64_*_x), with no stacked operand. The left operand must survive the load of
   the right one, a resident operand stays in the accumulator, and nothing in between may use
   __i64_extra. Values are volatile so nothing folds. */
#include "test.h"

typedef long long i64;
typedef unsigned long long u64;

volatile i64 vA = 100000000003LL, vB = 12345, vC = 98765, vD = 65537, vS = 3000000007LL;
volatile u64 vUA = 17375808098319191535ULL, vUB = 1000003ULL;

void test_signed_divide(void)
{
    i64 a = vA, b = vB;
    Assert(a / b == (8100445LL), "i64 /");
    Assert(a % b == (6478LL), "i64 %");
    Assert(-a / b == (-8100445LL), "neg / pos");
    Assert(-a % b == (-6478LL), "neg % pos");
    Assert(a / -b == (-8100445LL), "pos / neg");
    Assert(a % -b == (6478LL), "pos % neg");
}

void test_unsigned(void)
{
    u64 ua = vUA, ub = vUB;
    Assert(ua / ub == 17375755971051ULL, "u64 /");
    Assert(ua % ub == 278382ULL, "u64 %");
    Assert(ua * ub == 4985744995476538253ULL, "u64 *");
}

void test_multiply(void)
{
    i64 a = vA, b = vB;
    Assert(a * b == (1234500000037035LL), "i64 *");
    Assert(-a * b == (-1234500000037035LL), "neg * pos");
    Assert(a * -b == (-1234500000037035LL), "pos * neg");
}

void test_same_operand(void)
{
    i64 a = vS;
    Assert(a * a == (9000000042000000049LL), "x * x");
    Assert(a / a == (1LL), "x / x");
    Assert(a % a == (0LL), "x % x");
}

void test_constants(void)
{
    i64 a = vA, b = vB;
    Assert(a / 1000000007LL == (99LL), "i64 / constant");
    Assert(a % 1000000007LL == (999999310LL), "i64 % constant");
    Assert(a * 4000001LL == (400000100012000003LL), "i64 * constant");
    Assert(1000000000000000007LL / b == (81004455245038LL), "constant / i64");
    Assert(1000000000000000007LL % b == (5897LL), "constant % i64");
}

void test_resident(void)
{
    i64 a = vA, b = vB, c = vC, d = vD;
    Assert((a + b) * c == (9876501219550220LL), "resident * var");
    Assert(c * (a + b) == (9876501219550220LL), "var * resident");
    Assert((a + b) / c == (1012504LL), "resident / var");
    Assert((a + b) % c == (54788LL), "resident % var");
    Assert(c * 1000 / (b + d) == (1268LL), "var / resident");
    Assert(c * 1000 % (b + d) == (10624LL), "var % resident");
    Assert((a + b) / (a - b) == (1LL), "resident / resident");
}

void test_chained(void)
{
    i64 a = vA, b = vB, c = vC, d = vD;
    Assert(a / b + c % d * a == (3322800008200129LL), "two ops in one expression");
    Assert((a * b) / (c * d) == (190722LL), "products feed a divide");
    Assert(a * b % c + a / d == (1536365LL), "left operand survives the other op");
}

/* g divides and multiplies itself, so a call to it clobbers __i64_extra */
__attribute__((noinline)) i64 g(i64 x)
{
    return x / 7 + x % 11 + x * 3;
}

/* A left operand kept for a multiply or divide survives anything that uses
   __i64_extra before the operation: a call, another divide or multiply. */
void test_window(void)
{
    i64 a = vA, b = vB, c = vC;
    unsigned long n = (unsigned long)vD;
    unsigned short m = (unsigned short)vB;
    Assert(a * 3 / g(b) == (7731759LL), "left operand across a call");
    Assert((a + c) % g(b) == (27513LL), "resident left across a call");
    Assert((unsigned long long)n * g(c) == (20343405707ULL), "zero-extended long left across a call");
    Assert((unsigned long long)m * g(c) == (3832023795ULL), "zero-extended int left across a call");
    Assert(a * 3 / (b * 5) == (4860267LL), "left operand across a multiply");
    Assert(a * 3 % (c / b + 1) == (3LL), "left operand across a divide");
    Assert((unsigned long long)n * (unsigned long long)(a * b) == (7118450207588956331ULL), "zero-extended left across a multiply");
    Assert((unsigned long long)n + g(c) == (375948ULL), "zero-extended long + call");
    Assert(((unsigned long long)m ^ g(c)) == (298162ULL), "zero-extended int ^ call");
    Assert(((unsigned long long)n & g(c)) == (1ULL), "zero-extended long & call");
    Assert(((unsigned long long)m | g(c)) == (310459ULL), "zero-extended int | call");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("64-bit multiply and divide with the left operand in __i64_extra");
    suite_add_test(test_signed_divide);
    suite_add_test(test_unsigned);
    suite_add_test(test_multiply);
    suite_add_test(test_same_operand);
    suite_add_test(test_constants);
    suite_add_test(test_resident);
    suite_add_test(test_chained);
    suite_add_test(test_window);
    return suite_run();
}
