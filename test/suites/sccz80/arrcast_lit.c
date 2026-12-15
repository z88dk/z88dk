/* '{' after an incomplete array type is a compound literal, not this cast. */

int probe(void)
{
    return ((int[]){ 1, 2, 3 })[2];
}
