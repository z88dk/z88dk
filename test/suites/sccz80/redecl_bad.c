/* Declarations of one object with different types. Each is an error; none is run. */
extern int n1;
unsigned char n1 = 1;

extern unsigned char n2;
static const char *const n2[2] = { "a", "b" };

extern int n3;
extern long n3;

extern int n4[4];
int n4[5];

extern unsigned char *n5;
unsigned char n5[4];

extern int n6;
int n6(void);

extern int n7;
const int n7 = 4;

struct s { int a; };
struct t { int a; };
extern struct s n8;
struct t n8;

extern int (*n9)(int);
long (*n9)(int);

extern int n10;
int f(void) { extern char n10; return n10; }
