/* <: :> <% %> are the tokens [ ] { }. %: still starts a directive.
   Stringification keeps the digraph spelling. */
#define PICK a<:1:>
#define STR(x) #x
%:define N 4
int main(void)
{
    int a<:2:> = <%1, 2%>;
    const char *s = STR(<:);

    if (a<:0:> != 1 || PICK != 2)
        return 1;
    if (a<:0:> < a<:1:>)
        ;
    else
        return 2;
    if (s[0] != '<' || s[1] != ':' || s[2] != 0)
        return 3;
    if (N != 4)
        return 4;
    return 0;
}
