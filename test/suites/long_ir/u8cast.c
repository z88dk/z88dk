/* A cast in front of a u8 string literal in a static initialiser, `(const unsigned char *)u8"text"`. Only a plain
 * `"` was recognised after the cast, so a u8 literal was read as an identifier and a string.
 */
#include "test.h"

static const unsigned char *bytes = (const unsigned char *)u8"x\xc3\xa9";
static const char *text = (char *)u8"hi";
static const unsigned char *plain = (const unsigned char *)"plain";
static const unsigned char *twice = (const unsigned char *)(const char *)u8"ab";
static const char *bare = u8"bare";

static void test_cast_before_u8(void)
{
    assertEqual(bytes[0], 'x');
    assertEqual(bytes[1], 0xC3);
    assertEqual(bytes[2], 0xA9);
    assertEqual(bytes[3], 0);
    assertEqual(text[0], 'h');
    assertEqual(text[1], 'i');
    assertEqual(text[2], 0);
    assertEqual(plain[0], 'p');
    assertEqual(twice[0], 'a');
    assertEqual(twice[1], 'b');
    assertEqual(bare[0], 'b');
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("cast before a u8 literal");
    suite_add_test(test_cast_before_u8);
    return suite_run();
}
