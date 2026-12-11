/* Universal character names (C99, C23) in string and character literals. A string holds a UCN as the character's
 * UTF-8 bytes, as a u8 literal does; a character constant takes one only when it is ASCII.
 */
#include "test.h"

static const unsigned char *e_acute = (const unsigned char *)"\u00e9";
static const unsigned char *euro = (const unsigned char *)"\u20ac";
static const unsigned char *smile = (const unsigned char *)"\U0001F600";
static const unsigned char *raw_acute = (const unsigned char *)"é";
static const unsigned char *ascii = (const unsigned char *)"\u0041\u007a";
static const unsigned char *mixed = (const unsigned char *)"caf\u00e9" "!\x41\101";
static const char *u8_acute = u8"\u00e9";
static const unsigned char *edge2 = (const unsigned char *)"\u07ff\u0080";
static const unsigned char *edge3 = (const unsigned char *)"\uffff\u0800";
static const unsigned char *edge4 = (const unsigned char *)"\U0010FFFF\U00010000";

static void test_strings(void)
{
    assertEqual(e_acute[0], 0xC3);
    assertEqual(e_acute[1], 0xA9);
    assertEqual(e_acute[2], 0);
    assertEqual(sizeof("\u00e9"), 3);
    assertEqual(euro[0], 0xE2);
    assertEqual(euro[1], 0x82);
    assertEqual(euro[2], 0xAC);
    assertEqual(euro[3], 0);
    assertEqual(smile[0], 0xF0);
    assertEqual(smile[1], 0x9F);
    assertEqual(smile[2], 0x98);
    assertEqual(smile[3], 0x80);
    assertEqual(smile[4], 0);
    /* the same bytes as the character written directly */
    assertEqual(raw_acute[0], e_acute[0]);
    assertEqual(raw_acute[1], e_acute[1]);
    /* an ASCII UCN is one byte */
    assertEqual(ascii[0], 'A');
    assertEqual(ascii[1], 'z');
    assertEqual(ascii[2], 0);
    /* with adjacent literals and the ordinary escapes: cafe-acute ! A A */
    assertEqual(mixed[3], 0xC3);
    assertEqual(mixed[4], 0xA9);
    assertEqual(mixed[5], '!');
    assertEqual(mixed[6], 'A');
    assertEqual(mixed[7], 'A');
    assertEqual(mixed[8], 0);
    assertEqual((unsigned char)u8_acute[0], 0xC3);
    assertEqual((unsigned char)u8_acute[1], 0xA9);
    /* the first and last code point of each length */
    assertEqual(edge2[0], 0xDF); assertEqual(edge2[1], 0xBF); assertEqual(edge2[2], 0xC2); assertEqual(edge2[3], 0x80);
    assertEqual(edge3[0], 0xEF); assertEqual(edge3[1], 0xBF); assertEqual(edge3[2], 0xBF);
    assertEqual(edge3[3], 0xE0); assertEqual(edge3[4], 0xA0); assertEqual(edge3[5], 0x80);
    assertEqual(edge4[0], 0xF4); assertEqual(edge4[1], 0x8F); assertEqual(edge4[2], 0xBF); assertEqual(edge4[3], 0xBF);
    assertEqual(edge4[4], 0xF0); assertEqual(edge4[5], 0x90); assertEqual(edge4[6], 0x80); assertEqual(edge4[7], 0x80);
}

static void test_chars(void)
{
    assertEqual('\u0041', 65);
    assertEqual('\u007f', 127);
    assertEqual('\U00000020', 32);
    assertEqual('\u0024', '$');
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("universal character names");
    suite_add_test(test_strings);
    suite_add_test(test_chars);
    return suite_run();
}
