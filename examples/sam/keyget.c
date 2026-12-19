#include <stdio.h>

void main(void) {
  unsigned char a;
  while (1) {
    a = getk();
    /* fputs("a",stdout); */
    printf("%u\n", a);
  }

}
