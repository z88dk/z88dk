/* A folded-false condition falls through. A constant if keeps the
 * taken arm and still reaches the real return.
 */
int main(void)
{
    int x;

    if (1)
        x = 0;
    else
        return 1;
    if (x) return 1;
    x = 0;
    if (x) return 1;
    return 0;
}
