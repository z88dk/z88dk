/* A call to a read-only library function (strlen, strcmp, memcmp, abs, toupper ...) is
 * as pure as one to a pure function of this file, because the header marks it
 * __z88dk_pure: made once when the loop does not change what it reads (ADR 0173). hoist_* must lose the call to their loop;
 * keep_* must keep it: a store in the loop could change the string (the same limit as
 * GCC and clang), and a loop that changes the pointer. Results are checked against the
 * same loops through volatiles. The makefile reads the asm.
 */
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "test.h"

#define NI __attribute__((noinline))

static char text[16] = "ab!cd";
static unsigned int hits;

NI int hoist_len(const char *s)
{
    unsigned int i;
    for (i = 0; i < strlen(s); i++)
        if (s[i] == '!') return (int)i;
    return -1;
}

NI unsigned int hoist_sum(const char *s, int k)
{
    unsigned int i, t = 0;
    for (i = 0; i < 6; i++) t += (unsigned int)strlen(s) + (unsigned int)abs(k);
    return t;
}

/* strchr is expanded in line; it reads and writes nothing, so it does not keep the
   strlen in the same loop from moving, and it moves too */
NI unsigned int hoist_chr(const char *s, const char *t)
{
    unsigned int a = 0, r;
    for (r = 0; r < 9; r++) {
        a ^= (unsigned int)strlen(s);
        if (strchr(t, '!')) a++;
    }
    return a;
}

NI unsigned int hoist_more(const char *s, const char *t)
{
    unsigned int a = 0, r;
    for (r = 0; r < 9; r++)
        a += (unsigned int)atoi(s) + (unsigned int)strnlen(t, 3) + (strcasecmp(s, t) != 0);
    return a;
}

NI int keep_store(const char *s)          /* the store may change what strlen reads */
{
    unsigned int i;
    for (i = 0; i < strlen(s); i++) {
        hits++;
        if (s[i] == '!') return (int)i;
    }
    return -1;
}

NI unsigned int keep_ptr(const char *s)   /* the argument changes */
{
    unsigned int t = 0;
    while (*s) { t += (unsigned int)strlen(s); s++; }
    return t;
}

static void test_libc(void)
{
    volatile unsigned int vi, vt;
    unsigned int t;
    const char *p;

    Assert(hoist_len(text) == 2, "strlen in the loop condition");
    Assert(hoist_len("none") == -1, "no match");
    Assert(hoist_len("") == -1, "empty string");
    for (vt = 0, vi = 0; vi < 6; vi++) vt += 5 + 7;
    Assert(hoist_sum("abcde", -7) == vt, "strlen and abs in the loop body");
    hits = 0;
    Assert(keep_store(text) == 2, "store in the loop");
    Assert(hits == 3, "three trips");
    for (t = 0, p = text; *p; p++) { unsigned int n = 0; while (p[n]) n++; t += n; }
    Assert(keep_ptr(text) == t, "argument changes");
    for (vt = 0, vi = 0; vi < 9; vi++) vt += 12 + 3 + 1;
    Assert(hoist_more("12", "abcde") == vt, "atoi, strnlen, strcasecmp in a loop");
    for (vt = 0, vi = 0; vi < 9; vi++) { vt ^= 5; vt += 1; }
    Assert(hoist_chr("abcde", "x!y") == vt, "strchr in the loop with strlen");
    for (vt = 0, vi = 0; vi < 9; vi++) vt ^= 5;
    Assert(hoist_chr("abcde", "xyz") == vt, "strchr finds nothing");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("pure library functions");
    suite_add_test(test_libc);
    return suite_run();
}
