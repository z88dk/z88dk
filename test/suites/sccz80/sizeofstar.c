/* sizeof of a complete pointee, including the parenthesised form. */
struct S { int x; int y; };
extern struct S *sp;
extern int (*aq)[3];

int main(void)
{
    if (sizeof *sp != 4) return 1;
    if (sizeof(*sp) != 4) return 2;
    if (sizeof(*(sp)) != 4) return 3;
    if (sizeof *aq != 6) return 4;
    if (sizeof(*aq) != 6) return 5;
    return 0;
}
