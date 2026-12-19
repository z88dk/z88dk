
#include <spectrum.h>

char *testing = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

void main(void)
{
	/* Save a short block */
	tape_save("test",(void *)32768,testing,26);
}
