/* C23 preprocessor features: __has_include, __has_embed, __has_c_attribute
 * and #embed. The data files are embed_data.dat ("ABC", 0, 255) and the
 * empty embed_empty.dat. */
#include "test.h"

#if defined(__has_include) && __has_include(<stdio.h>)
#define HAVE_STDIO 1
#else
#define HAVE_STDIO 0
#endif

#if __has_include(<no_such_header_anywhere.h>)
#define HAVE_BOGUS 1
#else
#define HAVE_BOGUS 0
#endif

#if __has_include("embed_data.dat")
#define HAVE_LOCAL 1
#else
#define HAVE_LOCAL 0
#endif

#if __has_embed("embed_data.dat") == 1
#define EMBED_STATE_DATA 1
#endif
#if __has_embed("embed_empty.dat") == 2
#define EMBED_STATE_EMPTY 1
#endif
#if __has_embed("not_there.bin") == 0
#define EMBED_STATE_MISSING 1
#endif

#if __has_c_attribute(nodiscard) && __has_c_attribute(z88dk::callee) && __has_c_attribute(__noreturn__)
#define HAVE_ATTRS 1
#else
#define HAVE_ATTRS 0
#endif

#if __has_c_attribute(no_such_attribute)
#define HAVE_BOGUS_ATTR 1
#else
#define HAVE_BOGUS_ATTR 0
#endif

static const unsigned char all[] = {
#embed "embed_data.dat"
};
static const unsigned char head[] = {
#embed "embed_data.dat" limit(2)
};
static const unsigned char wrapped[] = {
#embed "embed_data.dat" prefix(0x7f,) suffix(,0x7e)
};
static const unsigned char empty_default[] = {
#embed "embed_empty.dat" if_empty(42)
};
static const unsigned char empty_nothing[] = {
#embed "embed_empty.dat" prefix(1,) suffix(,2)
9 };
static const unsigned char vendor[] = {
#embed "embed_data.dat" __limit__(1) clang::unknown(5)
};
static int line_after = __LINE__;

static void features(void)
{
    assertEqual(HAVE_STDIO, 1);
    assertEqual(HAVE_BOGUS, 0);
    assertEqual(HAVE_LOCAL, 1);
    assertEqual(HAVE_ATTRS, 1);
    assertEqual(HAVE_BOGUS_ATTR, 0);
#if defined(EMBED_STATE_DATA) && defined(EMBED_STATE_EMPTY) && defined(EMBED_STATE_MISSING)
    assertEqual(1, 1);
#else
    assertEqual(0, 1);
#endif
}

static void embedding(void)
{
    assertEqual((int)sizeof(all), 5);
    assertEqual(all[0], 'A'); assertEqual(all[2], 'C'); assertEqual(all[3], 0); assertEqual(all[4], 255);
    assertEqual((int)sizeof(head), 2);
    assertEqual(head[1], 'B');
    assertEqual((int)sizeof(wrapped), 7);
    assertEqual(wrapped[0], 0x7f); assertEqual(wrapped[1], 'A'); assertEqual(wrapped[6], 0x7e);
    assertEqual((int)sizeof(empty_default), 1);
    assertEqual(empty_default[0], 42);
    assertEqual((int)sizeof(empty_nothing), 1);
    assertEqual(empty_nothing[0], 9);
    assertEqual((int)sizeof(vendor), 1);
    assertEqual(vendor[0], 'A');
    /* the lines after an #embed keep their numbers */
    assertEqual(line_after, 64);
}

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    suite_setup("C23 preprocessor");
    suite_add_test(features);
    suite_add_test(embedding);
    return suite_run();
}
