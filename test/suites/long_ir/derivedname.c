/* A derived symbol may be longer than the 126-character field.
   The function and the static are each 63 characters. The two statics
   share their first 60 characters, so st_<fn>_<name> is the same for
   127 characters and differs at the next one. Both values must survive. */
int fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff(void)
{
    static int sssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssss = 41;
    static int ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssaaa = 1000;
    static int ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssbbb = 100;

    if (++sssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssss != 42)
        return 1;
    if (ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssaaa + ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssbbb + 2 != 1102)
        return 2;
    return 0;
}

int ggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg(void)
{
    goto LLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLL;
    return 3;
LLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLL:
    return 42;
}

int main(void)
{
    if (fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff() != 0)
        return 4;
    if (ggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg() != 42)
        return 5;
    return 0;
}
