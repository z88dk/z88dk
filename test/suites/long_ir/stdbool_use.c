/* <stdbool.h> works under every compiler and standard: it declares bool, true and false unless the standard has them as keywords. */
#include <stdbool.h>

bool f(int x)
{
    return x ? true : false;
}
