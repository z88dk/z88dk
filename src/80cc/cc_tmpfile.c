/* Temporary files for the compiler's own scratch renders.
 *
 * The lowerer renders a function several times into temporary files to compare
 * the results (and runs its text passes through them). When one cannot be
 * created the caller skips that comparison or pass, so the code it emits
 * changes. On Windows tmpfile() creates its file in the root of the current
 * drive with a name from a per-process counter; under parallel builds that
 * fails now and then, and the code changed from one build to the next (long_ir
 * tosbound on msys2). There it uses zcc's method (zcc.c tempname): _tempnam
 * with a prefix made of the process id and the time, so parallel processes
 * never share a name, and the file is opened to be deleted on close.
 * Any failure is reported once, so a fallback never changes the code unseen.
 */
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <process.h>
#include <time.h>
#endif

FILE *cc_tmpfile(void)
{
    FILE *fp = NULL;
#ifdef _WIN32
    char prefix[24], *name;
    snprintf(prefix, sizeof prefix, "80c%08X%04X", (unsigned)_getpid(),
             ((unsigned)time(NULL)) & 0xffff);
    if ((name = _tempnam(".\\", prefix)) != NULL) {
        fp = fopen(name, "w+bTD");      /* T: keep in memory if it can, D: delete on close */
        free(name);
    }
    if (!fp) fp = (tmpfile)();
#else
    fp = (tmpfile)();
#endif
    if (!fp) {
        static int warned;
        if (!warned++)
            fprintf(stderr, "z88dk-80cc: warning: cannot create a temporary file; "
                    "some optimisations are skipped and the code may differ\n");
    }
    return fp;
}
