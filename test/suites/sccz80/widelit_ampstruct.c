/* The address of a wide string is not a pointer to a 2-byte struct. */
struct S2 { char a; char b; };
struct S2 *p = &L"AB";
