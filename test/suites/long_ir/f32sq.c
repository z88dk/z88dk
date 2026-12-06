/* A sum of squares, `dx*dx + dy*dy`, in 32-bit float. A product pushed at its
 * definition for the helper that consumes it was also pushed when the same
 * value was both operands of the next product (`x * x`), so the register copy of
 * the operand was read from a slot that had never been written and the compiler
 * stopped with "f32-prepush operand ... is not on top of the stack". n-body
 * (support/benchmarks) is this shape.
 */
#include "test.h"

static double sumsq2(double a, double a2, double b, double b2)
{
    double dx = a - a2, dy = b - b2;
    return dx * dx + dy * dy;
}

static double sumsq3(double a, double a2, double b, double b2, double c, double c2)
{
    double dx = a - a2, dy = b - b2, dz = c - c2;
    return dx * dx + dy * dy + dz * dz;
}

struct pt { double x, y, z; };

static double dist2(struct pt *p, struct pt *q)
{
    double dx = p->x - q->x, dy = p->y - q->y, dz = p->z - q->z;
    return dx * dx + dy * dy + dz * dz;
}

static void test_f32sq(void)
{
    struct pt p = { 4.0, 6.0, 15.0 }, q = { 1.0, 2.0, 3.0 };

    Assert(sumsq2(4.0, 1.0, 6.0, 2.0) == 25.0, "two squares");
    Assert(sumsq3(4.0, 1.0, 6.0, 2.0, 15.0, 3.0) == 169.0, "three squares");
    Assert(dist2(&p, &q) == 169.0, "squares of field differences");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("32-bit float sum of squares");
    suite_add_test(test_f32sq);
    return suite_run();
}
