/* The address of a wide string is not a pointer to char[2]. */
char (*p)[2] = &L"AB";
