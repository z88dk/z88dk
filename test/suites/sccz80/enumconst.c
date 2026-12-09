/* Constant expressions in array bounds and static initialisers.
 *
 * An enum constant, a logical &&/|| chain, and a cast string literal are
 * all integer/address constants. A long index into a byte pointer keeps the
 * pointer type so the dereference is valid.
 *
 * The cast-string initialiser and long-index pointer dereference are
 * sccz80 coverage. 80cc still rejects both, so those two cases are guarded.
 */
#include "test.h"

typedef enum CORE_STATE {
    CORE_START = 0,
    CORE_INVALID,
    CORE_S1,
    NUM_CORE_STATES
} core_state_e;

static unsigned char enum_bound[NUM_CORE_STATES];
static unsigned long word_bound[NUM_CORE_STATES];
static unsigned char and_bound[1 && 1];
static unsigned char or_bound[0 || 1];
#ifndef __80CC
static unsigned char *cast_string = (unsigned char *)"cast";
#endif
static char *plain_string = "plain";

static void test_enum_bound(void)
{
    unsigned int i;

    assertEqual(sizeof(enum_bound), NUM_CORE_STATES);
    for (i = 0; i < NUM_CORE_STATES; i++)
        enum_bound[i] = (unsigned char)(i + 1);
    assertEqual(enum_bound[0], 1);
    assertEqual(enum_bound[NUM_CORE_STATES - 1], NUM_CORE_STATES);

    assertEqual(sizeof(word_bound), NUM_CORE_STATES * 4);
    word_bound[0] = 1UL;
    word_bound[NUM_CORE_STATES - 1] = 0x12345678UL;
    assertEqual(word_bound[0], 1UL);
    assertEqual(word_bound[NUM_CORE_STATES - 1], 0x12345678UL);
}

static void test_const_bounds(void)
{
    unsigned char local[NUM_CORE_STATES];
    unsigned long local_word[NUM_CORE_STATES];
    unsigned char local_and[NUM_CORE_STATES && 1];
    unsigned char local_or[NUM_CORE_STATES || 0];

    assertEqual(sizeof(local), NUM_CORE_STATES);
    assertEqual(sizeof(local_word), NUM_CORE_STATES * 4);
    assertEqual(sizeof(local_and), 1);
    assertEqual(sizeof(local_or), 1);
    assertEqual(sizeof(and_bound), 1);
    assertEqual(sizeof(or_bound), 1);
}

#ifndef __80CC
static void test_cast_string(void)
{
    assertEqual(cast_string[0], 'c');
    assertEqual(cast_string[3], 't');
    assertEqual(cast_string[4], '\0');
    assertEqual(plain_string[0], 'p');
    assertEqual(plain_string[5], '\0');
}
#endif

#ifndef __80CC
static void test_long_pointer(void)
{
    unsigned char buf[8];
    int words[4];
    int *wp = words;
    unsigned long uindex = 3;
    unsigned long windex = 2;
    long sindex = 2;
    unsigned int i;

    for (i = 0; i < sizeof(buf); i++)
        buf[i] = (unsigned char)(i + 1);
    assertEqual(*(buf + uindex), 4);
    *(buf + uindex) = 40;
    assertEqual(buf[3], 40);
    assertEqual(buf[uindex], 40);
    assertEqual(*(buf + sindex), 3);
    *(buf + sindex) = 30;
    assertEqual(buf[2], 30);
    assertEqual(*(buf + uindex + 1UL), 5);

    words[0] = 10;
    words[1] = 20;
    words[2] = 30;
    words[3] = 40;
    assertEqual(*(words + windex), 30);
    *(wp + windex) = 300;
    assertEqual(words[2], 300);
    assertEqual(words[windex], 300);
}
#endif

int suite_enumconst(void)
{
    suite_setup("Enum and constant array bounds");
    suite_add_test(test_enum_bound);
    suite_add_test(test_const_bounds);
#ifndef __80CC
    suite_add_test(test_cast_string);
    suite_add_test(test_long_pointer);
#endif
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_enumconst();
    exit(res);
}
