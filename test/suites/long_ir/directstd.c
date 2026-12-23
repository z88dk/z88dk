/* Compiled by z88dk-80cc itself, not via zcc. EXPECT_STD is -D. */
#ifndef EXPECT_STD
#error EXPECT_STD
#endif
#if __STDC_VERSION__ != EXPECT_STD
#error __STDC_VERSION__ does not match the language default
#endif
int main(void)
{
    return 0;
}
