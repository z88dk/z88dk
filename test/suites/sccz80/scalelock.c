/* Listing lock for scale_stacked_offset. No main: the makefile greps
   the assembly. A long or long long added on the left of a pointer is
   the stacked scale. A constant and a right-hand offset are not. */
struct S5 { char b[5]; };

int *near_ll(int *p, long long n)
{
    return n + p;
}

struct S5 *near_s_ll(struct S5 *p, long long n)
{
    return n + p;
}

int *near_l(int *p, long n)
{
    return n + p;
}

char *near_c(char *p, long long n)
{
    return n + p;
}

int *near_ll_right(int *p, long long n)
{
    return p + n;
}

int *near_ll_k(int *p)
{
    return (long long)1 + p;
}

int *__far far_ll(int *__far p, long long n)
{
    return n + p;
}

int *__far far_l(int *__far p, long n)
{
    return n + p;
}

struct S5 *__far far_s_l(struct S5 *__far p, long n)
{
    return n + p;
}

int *__far far_ll_k(int *__far p)
{
    return (long long)1 + p;
}
