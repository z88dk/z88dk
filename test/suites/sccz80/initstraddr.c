#include "test.h"

/* A file-scope string literal is an address constant. "s" + n
   decays to char. &"s"[i] is that character. A cast step and a
   subscript followed by +/- are locked in initscaleaddr.c. */

char *str_p = "abc" + 1;
char *str_i = &"abc"[1];
char *str_2 = "abcd" + 1 + 1;

struct StrH { char *p; char *q; };
struct StrH str_h = { "abc" + 1, &"xyz"[1] };

void test_str_addr(void)
{
    Assert(str_p[0] == 'b' && str_p[1] == 'c', "string + 1 reads bc");
    Assert(str_i[0] == 'b' && str_i[1] == 'c', "address of string[1] reads bc");
    Assert(str_2[0] == 'c', "string + 1 + 1 reads c");
    Assert(str_h.p[0] == 'b' && str_h.q[0] == 'y', "holder string offsets");
}

int suite_initstraddr(void)
{
    suite_setup("Static string address offset");
    suite_add_test(test_str_addr);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_initstraddr());
}
