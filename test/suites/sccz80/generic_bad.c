/* Rejected _Generic shapes. Each function is parsed far enough to name its error. */
int generic_no_match(void)
{
    return _Generic(1, long: 2);
}

int generic_two_defaults(int n)
{
    return _Generic(n, default: 1, int: 2, default: 3);
}

int generic_missing_colon(void)
{
    return _Generic(1, int 4);
}

int generic_not_a_type(void)
{
    return _Generic(1, nope: 1, default: 0);
}
