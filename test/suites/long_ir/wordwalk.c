/* A pointer homed in DE and stepped by a load: `while (*p++) n++` over words. The load
   goes through DE, but was taken to leave the pointer there, so the next pass read from
   the value just loaded. Wrong on the gbz80, the KC160 and the Rabbits. The other loops
   are the same walk in other shapes and widths. */
#include "test.h"
#define NI __attribute__((noinline))

int a[]={3,4,5,6,0,9}; long l[]={3,4,5,0,7}; char c[]={1,2,3,0}; const char *t[]={"a","b","c",0}; int out[8]; int g;
static NI int w_1(const int *p){int n=0; while(*p++) n++; return n;}
static NI int w_2(const int *p){int n=0; while(*p){n++; p++;} return n;}
static NI int w_3(const int *p){int n=0; while(*p--) n++; return n;}
static NI int w_4(const long *p){int n=0; while(*p++) n++; return n;}
static NI int w_5(const long *p){int n=0; while(*p){n++;p++;} return n;}
static NI int w_6(const char **p){int n=0; while(*p++) n++; return n;}
static NI int w_7(const int *p){int s=0,v; while((v=*p++)!=0) s+=v; return s;}
static NI void w_8(const int *p,int *q){ while((*q++=*p++)!=0); }
static NI int w_9(const int *p,int k){int n=0; while(*p++!=k) n++; return n;}
static NI int w_a(const int *p){int v; do { v=*p; g=v; p++; } while(v); return g;}
static NI const int *w_b(const int *p){ while(*p) p++; return p;}
static NI const int *w_c(const int *p){ while(*p++); return p;}
static NI int w_d(int *p){int n=0; while((*p++)>0) n+=2; return n;}
static NI int w_e(const char *p){int n=0; while(*p++) n++; return n;}
static NI int w_f(const int *p){int n=0; while(*p) {p+=2; n++;} return n;}
static NI int w_g(const int *p){int s=0,v; while((v=*p)!=0){s+=v; g=s^v; s+=v&1; p++;} return s+g;}
static NI int w_h(const int *p,int *q){int n=0; while((*q=*p)!=0){n+=*q; p++; q++;} return n;}
int z[]={0,7,7};

void test_step_in_test(void)
{
    Assert(w_1(a) == 4 && w_1(a + 1) == 3, "while (*p++)");
    Assert(w_3(z + 2) == 2, "while (*p--)");
    Assert(w_4(l) == 3, "a long");
    Assert(w_6(t) == 3, "a pointer to a pointer");
    Assert(w_9(a, 6) == 3 && w_d(a) == 8, "compared with a value");
    Assert(w_c(a) - a == 5, "the pointer after the loop");
    Assert(w_e(c) == 3, "bytes");
}

void test_value_used(void)
{
    Assert(w_7(a) == 18, "a sum");
    w_8(a, out); Assert(out[0] == 3 && out[3] == 6 && out[4] == 0, "a copy");
    out[2] = 0; Assert(w_h(a, out) == 18 && out[2] == 5, "a copy, stepped apart");
    Assert(w_g(a) == 38 && w_a(a) == 0, "read, used twice, then stepped");
}

void test_step_apart(void)
{
    Assert(w_2(a) == 4 && w_5(l) == 3 && w_b(a) - a == 4 && w_f(a) == 2, "stepped in the body");
}

int main(int argc, char *argv[])
{
    suite_setup("Walking a word array");
    suite_add_test(test_step_in_test);
    suite_add_test(test_value_used);
    suite_add_test(test_step_apart);
    return suite_run();
}
