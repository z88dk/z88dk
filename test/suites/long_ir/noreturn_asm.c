extern void ok(int);
[[noreturn]] extern void die(int code, int line);
int f(int x, int y)
{
    if (x < 0) die(1, 10);
    ok(x);
    if (y < 0) die(2, 20);
    return x + y;
}
int h(int x) { if (x) die(3, 4); else die(5, 6); }
