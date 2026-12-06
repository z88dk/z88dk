/* A parameter homed in an index register and stepped in a loop is read after
 * the loop into DE while HL holds another value: the read must come from the
 * index register, not from the parameter's stale frame slot (kc160 has a native
 * `ld de,(sp+n)` that took the slot).
 */
#include "test.h"

static int after_break(int n) { int s = 0; while (n > 0) { if (s > 20) break; s += n; n--; } return s * 100 + n; }
static int after_count(int n) { int s = 0; while (n > 0) { s += n; n--; } return s * 100 + n; }
static int after_step(int n, int k) { int s = 0; while (n > 0) { s += n; n -= k; } return s * 100 + n; }

static void t(void)
{
    assertEqual(after_break(3), 600);
    assertEqual(after_break(10), 2707);
    assertEqual(after_count(4), 1000);
    assertEqual(after_count(0), 0);
    assertEqual(after_step(7, 3), 1198);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("index home read");
    suite_add_test(t);
    return suite_run();
}
