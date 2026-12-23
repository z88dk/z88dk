/* main already returns on every path once a condition folds.
 * The trailing synthetic return must not sit after that return.
 */
int main(void)
{
    int x = 1;

    if (x) return 0;
    if (x) return 1;
}
