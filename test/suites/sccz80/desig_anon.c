/* Two designators into one anonymous member are two partial spans. */
struct Outer { int n; struct { int x, y; }; };
struct Outer m = { .x = 1, .y = 2 };
