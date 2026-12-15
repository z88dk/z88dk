/* init() looks up a raw global name. __func__ is a local static, so an
   initialiser does not see it. A brace list of the same name fails the
   same way. The same is true of any local static. */
int f(void)
{
    static const char *p = __func__;

    return p[0];
}
