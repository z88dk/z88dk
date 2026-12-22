/* typeof and _Generic name variables when they are not the operators.
   The operators are the forms followed by '('. */
int main(void)
{
    int typeof = 4;
    int _Generic = 4;

    typeof = typeof + 1;
    _Generic = _Generic + 1;
    if (typeof != 5 || _Generic != 5)
        return 1;
    if (sizeof(typeof(int)) != sizeof(int))
        return 2;
    if (_Generic(typeof, int: 3, default: 9) != 3)
        return 3;
    return 0;
}
