/* [C23] A u8 string literal has element type char8_t, which is unsigned char; a plain string stays char. */
#include "test.h"
static const unsigned char *up = u8"héllo";
static unsigned char arr[] = u8"abc";
static void t(void)
{
    Assert(_Generic(u8"a"[0], unsigned char: 1, default: 0), "u8 element type");
    Assert(_Generic("a"[0], char: 1, default: 0), "plain string unchanged");
    Assert(_Generic(u8"a", unsigned char *: 1, default: 0), "u8 decays to unsigned char *");
    Assert(sizeof(u8"abc") == 4, "u8 sizeof");
    Assert(up[0] == 'h' && up[1] == 0xC3 && up[2] == 0xA9, "utf-8 bytes");
    Assert(arr[0] == 'a' && arr[2] == 'c' && sizeof(arr) == 4, "u8 array init");
    Assert(u8"é"[0] > 127, "high byte is unsigned");
}
int main(int argc, char *argv[]) { (void)argc; (void)argv; suite_setup("C23 u8 strings are char8_t"); suite_add_test(t); return suite_run(); }
