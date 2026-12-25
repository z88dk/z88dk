/* Unary + on a non-arithmetic operand is rejected.
   Pointer, array, function, void and struct each diagnose.
   80cc rejects every unary +, so this file is not in that leg. */

int up_x;
int *up_p = &up_x;
int up_f(void) { return 1; }
struct UpS { int a; };

void up_ptr(void) { +up_p; }
void up_arr(void) { int up_a[2]; +up_a; }
void up_func(void) { +up_f; }
void up_void(void) { +(void)0; }
void up_struct(void) { struct UpS s; s.a = 1; +s; }
