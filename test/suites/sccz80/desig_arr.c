/* Two chains into the same array element are rejected. */
struct In { int x, y; };
struct In arr[3] = { [1].y = 8, [1].x = 9 };
