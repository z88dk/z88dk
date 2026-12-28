/* Declarations of one object that agree. None of these is diagnosed. */
extern int a1[];
int a1[4];
extern int a2[4];
extern int a2[];

extern const char *const a3[];
const char *const a3[] = { "a", "b" };

struct s;
extern struct s a4;
struct s { int a; };
struct s a4;

enum e { A, B };
extern enum e a5;
enum e a5;

extern int (*a6)(int, char *);
int (*a6)(int a, char *b);
extern int (*a7)();
int (*a7)(int);
extern int (*a8)(const int);
int (*a8)(int);

typedef unsigned char u8;
extern u8 a9;
unsigned char a9;

typedef const char ca[3];
extern ca a10;
const char a10[3];

extern int a11[][3];
int a11[2][3];

/* another object of the same name in a function */
extern int x;
int f1(void) { extern int x; return x; }
int f2(void) { enum { x = 3 }; return x; }
int f3(void) { char x = 1; return x; }
int f4(char x) { return x; }
int x;

/* the const of a parameter is not part of the type of the function */
int g1(const int);
int g1(int v) { return v; }
int g2(int);
int g2(const int v) { return v; }
