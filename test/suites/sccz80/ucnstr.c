int main(void)
{
    char *s = "\u0041";
    char *e = "\u00e9";
    char *U = "\U00000042";

    if (s[0] != 'A' || s[1] != 0) return 1;
    if ('\u0041' != 'A') return 2;
    if ((unsigned char)e[0] != 0xC3) return 3;
    if ((unsigned char)e[1] != 0xA9) return 4;
    if (e[2] != 0) return 5;
    if (U[0] != 'B' || U[1] != 0) return 6;
    if (sizeof("\u00e9") != 3) return 7;
    return 0;
}
