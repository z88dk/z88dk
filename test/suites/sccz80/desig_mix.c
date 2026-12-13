/* A chain after a full initialiser of the same member is rejected. */
struct In { int x, y; };
struct N { struct In in; int id; };
struct N m = { .in = { 1, 2 }, .in.x = 9 };
