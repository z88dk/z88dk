#include "test.h"

extern int test_crc32(void);

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += test_crc32();
    return res;
}
