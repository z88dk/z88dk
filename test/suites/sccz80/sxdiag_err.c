/* Five unary-plus errors in the repeated operand of a shift-xor hit,
   and two on a miss. The hit must not count the right-hand copies. */
unsigned char plus5(unsigned char *p, unsigned char *q)
{
    return (p[+ + + + + q] << 1) ^ (((p[+ + + + + q] >> 7) & 1) * 27);
}

unsigned char plus_miss(unsigned char *p, unsigned char *q)
{
    return (p[+q] << 1) ^ (p[+q]);
}
