/* A second chain into the same member is rejected. .in.y must not be dropped. */
struct In { int x, y; };
struct N { struct In in; int id; };
struct N m = { .in.y = 1, .in.x = 2 };
