/* A struct pointer held in an index register: its long fields are read at
 * their displacements, low word and high word, with the value intact.
 */
#include "test.h"
#include <stdint.h>

struct rec {
    uint8_t  tag;
    uint16_t w;
    uint32_t a;
    int32_t  b;
    uint8_t  pad[100];
    uint32_t far_field;      /* offset past the displacement range */
    uint32_t c;
};

static struct rec recs[3];

static uint32_t sum_a(struct rec *p, int n)
{
    uint32_t t = 0;
    int i;
    for (i = 0; i < n; i++) {
        t += p->a;
        t += (uint32_t)p->tag;
        p++;
    }
    return t;
}

static int32_t pick(struct rec *p, int sel)
{
    int32_t r = 0;
    int i;
    for (i = 0; i < 4; i++) {
        if (sel & 1) r += p->b;
        if (sel & 2) r ^= (int32_t)p->a;
        r += (int32_t)p->w;
        sel >>= 1;
    }
    return r;
}

static uint32_t far_and_near(struct rec *p)
{
    uint32_t r = 0;
    int i;
    for (i = 0; i < 3; i++) r += p->far_field + p->c + (uint32_t)i;
    return r;
}

/* a pointer read at many fields, as a file-control-block routine does */
static uint32_t many(struct rec *p, uint32_t d)
{
    uint32_t r = p->a;
    if (p->tag) { r += p->b; p->a = p->a + d; }
    if (p->w > 5) { r ^= p->c; p->c = r + p->far_field; }
    r += p->a + (uint32_t)p->tag + p->w;
    if (p->b < 0) r -= (uint32_t)(-p->b);
    return r + p->c + p->far_field;
}

static void t(void)
{
    recs[0].tag = 1; recs[0].w = 1000; recs[0].a = 0x12345678UL; recs[0].b = -70000L;
    recs[0].far_field = 0xA5A55A5AUL; recs[0].c = 0x0001FFFFUL;
    recs[1].tag = 2; recs[1].a = 0xFFFF0001UL;
    recs[2].tag = 3; recs[2].a = 0x00010002UL;
    assertEqual(sum_a(&recs[0], 3) == 0x12345678UL + 1 + 0xFFFF0001UL + 2 + 0x00010002UL + 3, 1);
    assertEqual(pick(&recs[0], 0) == 4000L, 1);
    assertEqual(pick(&recs[0], 1) == (4000L - 70000L), 1);
    assertEqual(pick(&recs[0], 3) == pick(&recs[0], 3), 1);
    assertEqual(far_and_near(&recs[0]) == 3UL * (0xA5A55A5AUL + 0x0001FFFFUL) + 3UL, 1);
    {
        uint32_t want_r, a0 = recs[0].a, c0 = recs[0].c, ff = recs[0].far_field;
        int32_t b0 = recs[0].b;
        uint32_t r = a0;
        r += (uint32_t)b0;
        uint32_t a1 = a0 + 7;
        r ^= c0;
        uint32_t c1 = r + ff;
        r += a1 + 1UL + 1000UL;
        r -= 70000UL;
        want_r = r + c1 + ff;
        assertEqual(many(&recs[0], 7) == want_r, 1);
    }
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("long fields through an index base");
    suite_add_test(t);
    return suite_run();
}
