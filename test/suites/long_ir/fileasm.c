#asm
	PUBLIC	_fileasm_seven
._fileasm_seven
	ld	hl,7
	ret
#endasm
/* A file-scope #asm block as the very first thing in the file. The top-level
 * loop asked the tokeniser for a token (to look for attributes and specifiers)
 * before it looked for #asm, and the tokeniser, which holds one line at a time,
 * tried to read the whole block and gave up: "unterminated asm block". A block
 * after a function was fine, so only a file that starts with one failed
 * (libsrc/target/rex/graphics/DsDisplayEllipse.c). */

#include "test.h"

extern int fileasm_seven(void);

#asm
	PUBLIC	_fileasm_nine
._fileasm_nine
	ld	hl,9
	ret
#endasm

extern int fileasm_nine(void);

static void test_fileasm(void)
{
    Assert(fileasm_seven() == 7, "asm block first in the file");
    Assert(fileasm_nine() == 9, "asm block between declarations");
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("file-scope asm first in a file");
    suite_add_test(test_fileasm);
    return suite_run();
}
