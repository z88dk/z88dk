/* Objects in far memory: __banked variables, and what a __far pointer points to. Every way to read and
   write one goes through the far routines. The ones here put bank 1 at far_area. near_area is what lies at
   the same 16 bit address, and must not be touched. */
#include "test.h"
#include <string.h>

#define SIZE 64

unsigned char near_area[SIZE], far_area[SIZE];

struct item { char tag; int n; unsigned lo:3, hi:7, wide:12; int list[3]; char *name; struct { char x; long y; } in[2]; };

extern __banked unsigned char byte;         /* each at near_area + 0 of bank 1 */
extern __banked int word;
extern __banked long big;
extern __banked char *text;
extern __banked unsigned char bytes[4];
extern __banked int words[4];
extern __banked int grid[3][4];
extern __banked struct item item;

#asm
    PUBLIC  _byte, _word, _big, _text, _bytes, _words, _grid, _item
    PUBLIC  l_far_mapaddr, __far_start, __far_page, __far_end
    defc    _byte = _near_area + 65536
    defc    _word = _near_area + 65536
    defc    _big = _near_area + 65536
    defc    _text = _near_area + 65536
    defc    _bytes = _near_area + 65536
    defc    _words = _near_area + 65536
    defc    _grid = _near_area + 65536
    defc    _item = _near_area + 65536
    SECTION code_user
l_far_mapaddr:
    ld      d,0
__far_start:
__far_end:
    ret
__far_page:                                 ; ebc = far address; hl = where it is
    ld      h,b
    ld      l,c
    ld      a,e
    and     a
    ret     z                               ; near
    push    bc
    ld      bc,_far_area
    add     hl,bc
    ld      bc,_near_area
    and     a
    sbc     hl,bc
    pop     bc
    ret
    SECTION code_compiler
#endasm

static int  one = 1, two = 2, calls;
static char string[8];

#define FAR(type) ((type * __far)(0x10000L + (unsigned int)near_area))

static void start(void)
{
    memset(near_area, 100, SIZE);
    memset(far_area, 0, SIZE);
    strcpy(string, "abcdef");
    calls = 0;
}

static int near_is_same(void)
{
    unsigned char i;

    for (i = 0; i < SIZE; i++)
        if (near_area[i] != 100) return 0;
    return 1;
}

/* the object, as near code sees what is in far memory */
#define IS(type) (*(type *)far_area)

static void test_scalars(void)
{
    int r;

    start();
    byte = 3;
    Assert(IS(unsigned char) == 3, "byte = 3");
    byte++; ++byte;
    Assert(IS(unsigned char) == 5, "byte++");
    byte--;
    Assert(IS(unsigned char) == 4, "byte--");
    r = byte++;
    Assert(r == 4 && byte == 5, "r = byte++");
    r = --byte;
    Assert(r == 4 && byte == 4, "r = --byte");
    r = byte += 3;
    Assert(r == 7 && byte == 7, "r = byte += 3");
    byte |= 8; byte &= ~1; byte ^= 0x20; byte <<= 1;
    Assert(IS(unsigned char) == 0x5c, "byte |= &= ^= <<=");
    byte = 255; byte++;
    Assert(IS(unsigned char) == 0 && far_area[1] == 0, "a byte wraps");

    word = 300; word *= two; word -= 1; word /= 2; word %= 100;
    Assert(IS(int) == 99, "word");
    r = 0;
    while (word > 90) { word--; r++; }
    Assert(r == 9 && IS(int) == 90, "a loop on word");
    word = word == 90 ? word + one : 0;
    Assert(IS(int) == 91, "word in ?:");

    big = 65535; big++; big += 0x10000;
    Assert(IS(long) == 0x20000, "big");
    Assert(big-- == 0x20000 && IS(long) == 0x1ffff, "big--");
    Assert(near_is_same(), "scalars: near memory");
}

static void test_pointer(void)
{
    char c;

    start();
    text = string;
    c = *text++;
    Assert(c == 'a' && IS(char *) == string + 1, "*text++");
    Assert(text[one] == 'c' && *text == 'b', "text[one]");
    *text++ = 'x'; text[1] = 'y'; text += 2;
    Assert(strcmp(string, "axcyef") == 0, "a store through text");
    Assert(IS(char *) == string + 4 && text - string == 4, "text += 2");
    Assert(near_is_same(), "pointer: near memory");
}

static void test_arrays(void)
{
    int i, r;
    unsigned char * __far p;

    start();
    bytes[2] = 3; bytes[one] = 4; bytes[two]++; --bytes[one]; bytes[0] += two; *(bytes + 3) = 9; *(bytes + two) += 1;
    Assert(far_area[0] == 2 && far_area[1] == 3 && far_area[2] == 5 && far_area[3] == 9, "bytes");
    r = bytes[two] + bytes[1] * 2;
    Assert(r == 11, "reads of bytes");
    p = &bytes[1];
    Assert(*p == 3 && p[one] == 5 && p[-1] == 2 && p[-one] == 2, "a pointer to bytes[1]");
    Assert(&bytes[3] - p == 2 && p + 1 == &bytes[2], "pointers to bytes");
    i = 1;
    bytes[i++] += 5;
    Assert(i == 2 && far_area[1] == 8 && far_area[2] == 5, "bytes[i++] += 5");
    r = bytes[i--]--;
    Assert(i == 1 && r == 5 && far_area[2] == 4, "bytes[i--]--");

    start();
    for (i = 0; i < 4; i++) words[i] = i * 100;
    for (i = 0, r = 0; i < 4; i++) r += words[i];
    Assert(r == 600 && ((int *)far_area)[3] == 300, "words");
    words[one] <<= 1; words[0] = words[3] = words[two];
    Assert(IS(int) == 200 && ((int *)far_area)[1] == 200 && ((int *)far_area)[3] == 200, "a chain of stores");

    start();
    grid[1][2] = 7; grid[two][one] = 8; grid[one][two]++; *(grid[2] + one) -= 3;
    Assert(((int *)far_area)[6] == 8 && ((int *)far_area)[9] == 5 && grid[two][1] == 5, "grid");
    Assert(sizeof(bytes) == 4 && sizeof(grid) == 24 && sizeof(grid[0]) == 8, "sizes");
    Assert(near_is_same(), "arrays: near memory");
}

static void test_far_pointers(void)
{
    unsigned char * __far p;
    unsigned char * __far end;
    int * __far w;
    long r;
    int i;

    start();
    for (i = 0; i < 8; i++) far_area[i] = i + 1;
    p = FAR(unsigned char);
    end = p + 8;
    for (r = 0; p < end; ) r += *p++;
    Assert(r == 36, "r += *p++");
    p = FAR(unsigned char);
    r = (long)*p++;
    r += *++p;
    r += *p--;
    Assert(r == 7 && *p == 2, "*p++, *++p and *p--");
    p = FAR(unsigned char);
    end = p + 16;
    i = 8;
    while (i--) *end++ = *p++;
    Assert(memcmp(far_area, far_area + 16, 8) == 0, "*q++ = *p++");
    (*p)++; ++*p; *p += one; *--p = 50;
    Assert(far_area[8] == 3 && far_area[7] == 50, "a step through a far pointer");
    w = FAR(int);
    *w++ = 1000; *w = 2000; w[one] = w[-1] + *w;
    Assert(((int *)far_area)[2] == 3000 && *(one ? w : w + 1) == 2000, "int");
    w = words;
    Assert(w == FAR(int) && w[one] == 2000, "a far array is a far pointer");
    w = one ? words : &words[2];
    *(two, w) = 5; (*(two, w))++; (*(one ? w : 0)) += 2;
    Assert(IS(int) == 8, "through a comma and ?:");
    Assert(near_is_same(), "far pointers: near memory");
}

static struct item * __far where(void)
{
    calls++;
    return FAR(struct item);
}

static void test_struct(void)
{
    struct item * __far p = &item;
    struct item *is = (struct item *)far_area;

    start();
    item.tag = 1; item.n = 500; item.n++; item.tag += two; item.list[two] = 6; item.list[one]--;
    item.in[1].y = 70000; item.in[one].y += 1; item.in[0].x = 'x'; item.name = string; item.name++;
    Assert(is->tag == 3 && is->n == 501 && is->list[2] == 6 && is->list[1] == -1, "members");
    Assert(is->in[1].y == 70001 && item.in[one].y == 70001 && is->in[0].x == 'x', "nested members");
    Assert(*item.name == 'b' && item.name[one] == 'c', "a near pointer in a far struct");

    item.lo = 5; item.hi = 100; item.wide = 0x7bc; item.hi++; item.wide += 1; item.lo ^= 2;
    Assert(is->lo == 7 && is->hi == 101 && is->wide == 0x7bd, "bit-fields");
    Assert(item.lo == 7 && item.hi == 101 && item.wide == 0x7bd && is->list[0] == 0 && is->n == 501, "bit-field reads");

    p->n = 9; p->n--; p->tag = 0; p->lo = 1; p->list[one] = 4; (&item)->list[0] = 2;
    Assert(is->n == 8 && is->tag == 0 && is->lo == 1 && is->hi == 101 && is->list[1] == 4 && item.list[0] == 2, "members by pointer");
    where()->n += 5;
    where()->list[one]++;
    ++where()->tag; --where()->tag;
    Assert(calls == 4 && is->n == 13 && is->list[1] == 5, "the address is evaluated once");
    Assert(near_is_same(), "struct: near memory");
}

#ifdef __80CC
static struct item kept;

static void test_struct_copy(void)
{
    struct item *is = (struct item *)far_area;

    start();
    memset(&kept, 7, sizeof(kept));
    kept.n = 1234;
    item = kept;
    Assert(memcmp(far_area, &kept, sizeof(kept)) == 0 && far_area[sizeof(kept)] == 0, "far = near");
    item.n = 4321; is->tag = 1;
    {
        struct item local = item;

        kept = item;
        Assert(kept.n == 4321 && kept.tag == 1 && memcmp(&kept, far_area, sizeof(kept)) == 0, "near = far");
        Assert(memcmp(&kept, &local, sizeof(kept)) == 0, "an initialiser from far");
    }
    item.in[0] = item.in[1];
    Assert(memcmp(&is->in[0], &is->in[1], sizeof(is->in[0])) == 0, "far = far");
    Assert(near_is_same(), "struct copy: near memory");
}
#endif

int suite_banked(void)
{
    suite_setup("Banked objects");
    suite_add_test(test_scalars);
    suite_add_test(test_pointer);
    suite_add_test(test_arrays);
    suite_add_test(test_far_pointers);
    suite_add_test(test_struct);
#ifdef __80CC
    suite_add_test(test_struct_copy);
#endif
    return suite_run();
}

int main(int argc, char *argv[])
{
    int res = 0;

    res += suite_banked();
    exit(res);
}
