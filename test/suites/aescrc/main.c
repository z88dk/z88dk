#include "test.h"

extern int test_crc32(void);
extern int test_crc16(void);
extern int test_crc8(void);
extern int test_aes(void);
extern int test_aes_use_table(void);

int main(int argc, char *argv[])
{
    int res = 0;

    (void)argc;
    (void)argv;
    res += test_crc32();
    res += test_crc16();
    res += test_crc8();
    res += test_aes();
    res += test_aes_use_table();
    return res;
}
