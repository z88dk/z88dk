/* --no-c23: bool, constexpr and static_assert are ordinary identifiers again,
 * and a user typedef named bool wins even with C23 keywords enabled. */
typedef int bool;
int constexpr = 3;
int static_assert(int x) { return x + 1; }
int use(void)
{
    bool b = static_assert(constexpr);
    return b;
}

/* typeof is only a keyword with C23 on */
int typeof(int x) { return x; }
int typeof_user(void) { return typeof(3); }
