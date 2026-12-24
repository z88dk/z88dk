/* string.h does not declare the _callee names here, so none may be called */
#define __STDC_ABI_ONLY
#include <string.h>
char *f(char *d, char *s, unsigned n) { char *r = memcpy(d, s, n); return r + 1; }
void *g(char *d, int c, unsigned n) { return memset(d, c, n); }
char *h(char *d, char *s) { char *r = strcpy(d, s); return r + strlen(s); }
int main(void) { return 0; }
