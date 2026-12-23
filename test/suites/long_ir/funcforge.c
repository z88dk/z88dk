/* A file-scope object with the derived __func__ name, but not a const char
   array of the function name, is not the predefined identifier. */
static char st_main___func__[3] = "zz";

int main(void)
{
    if (__func__[0] == 'z')
        return 5;
    if (__func__[0] != 'm' || __func__[1] != 'a' || __func__[4] != 0)
        return 1;
    return 0;
}
