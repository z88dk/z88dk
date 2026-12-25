#include "test.h"

/* A K&R struct or union parameter is passed by value, the same way a
   prototype parameter is. The bytes that arrive match the caller's object. */

struct S { int a; int b; };
struct Odd { char c; };
struct Big { unsigned char b[13]; };
struct Mixed { char c; int a; };
struct Inner { int a; int b; };
struct Outer { struct Inner in; int c; };
union U { int i; char c; };

int proto_s(struct S s)
{
    return s.a + s.b;
}

int knr_s(s)
struct S s;
{
    return s.a + s.b;
}

int knr_s_declared(struct S s);

int knr_s_declared(s)
struct S s;
{
    return s.a + s.b;
}

int proto_odd(struct Odd s)
{
    return s.c;
}

int knr_odd(s)
struct Odd s;
{
    return s.c;
}

int proto_big(struct Big s)
{
    int i;
    int n;

    n = 0;
    for (i = 0; i < 13; i++)
        n += s.b[i];
    return n;
}

int knr_big(s)
struct Big s;
{
    int i;
    int n;

    n = 0;
    for (i = 0; i < 13; i++)
        n += s.b[i];
    return n;
}

int proto_mixed(struct Mixed s)
{
    return s.c + s.a;
}

int knr_mixed(s)
struct Mixed s;
{
    return s.c + s.a;
}

int proto_outer(struct Outer s)
{
    return s.in.a + s.in.b + s.c;
}

int knr_outer(s)
struct Outer s;
{
    return s.in.a + s.in.b + s.c;
}

int proto_u(union U u)
{
    return u.i;
}

int knr_u(u)
union U u;
{
    return u.i;
}

void test_knrstruct(void)
{
    struct S s;
    struct Odd o;
    struct Big big;
    struct Mixed m;
    struct Outer out;
    union U u;
    int i;
    int sum;

    s.a = 2;
    s.b = 5;
    Assert(proto_s(s) == 7, "prototype struct");
    Assert(knr_s(s) == 7, "K&R struct");
    Assert(knr_s_declared(s) == 7, "prototype then K&R struct");

    o.c = 9;
    Assert(proto_odd(o) == 9, "prototype one-byte struct");
    Assert(knr_odd(o) == 9, "K&R one-byte struct");

    sum = 0;
    for (i = 0; i < 13; i++) {
        big.b[i] = (unsigned char)(i + 1);
        sum += i + 1;
    }
    Assert(proto_big(big) == sum, "prototype 13-byte struct");
    Assert(knr_big(big) == sum, "K&R 13-byte struct");
    Assert(knr_big(big) == proto_big(big), "K&R matches the prototype copy");

    m.c = 4;
    m.a = 30;
    Assert(proto_mixed(m) == 34, "prototype char then int");
    Assert(knr_mixed(m) == 34, "K&R char then int");

    out.in.a = 1;
    out.in.b = 2;
    out.c = 3;
    Assert(proto_outer(out) == 6, "prototype nested struct");
    Assert(knr_outer(out) == 6, "K&R nested struct");

    u.i = 9;
    Assert(proto_u(u) == 9, "prototype union");
    Assert(knr_u(u) == 9, "K&R union");
}

int suite_knrstruct(void)
{
    suite_setup("K&R struct parameter");
    suite_add_test(test_knrstruct);
    return suite_run();
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    exit(suite_knrstruct());
}
