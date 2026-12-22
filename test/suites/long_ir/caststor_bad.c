/* A storage class inside a type name is not a cast. */
#if CASE == 0
int main(void) { return (int static)1; }
#elif CASE == 1
int main(void) { return (int extern)1; }
#elif CASE == 2
int main(void) { return (int typedef)1; }
#elif CASE == 3
int main(void) { return (int register)1; }
#elif CASE == 4
int main(void) { return (int auto)1; }
#elif CASE == 5
int main(void) { return sizeof(int static); }
#else
#error bad CASE
#endif
