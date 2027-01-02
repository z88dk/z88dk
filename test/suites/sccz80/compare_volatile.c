/* Assembly lock for volatile reads through operators, member lookup and
   pointer derefs. compare_const.c checks the values; this checks that the
   load survives at -O0 (copt off) and -O2 (copt on). */
volatile int cv_value = 5;

struct cv_struct {
    int x;
};

volatile struct cv_struct cv_s = {5};
volatile struct cv_struct *cv_sp = &cv_s;
static int cv_target = 5;
volatile int *cv_pv = &cv_target;
int * volatile cv_vp = &cv_target;

int cv_direct(void) { return cv_value < 70000L; }
int cv_add0(void) { return (cv_value + 0) < 70000L; }
int cv_or0(void) { return (cv_value | 0) < 70000L; }
int cv_andmask(void) { return (cv_value & 0x7fff) < 70000L; }
int cv_not(void) { return (!cv_value) < 70000L; }
int cv_shl0(void) { return (cv_value << 0) < 70000L; }
int cv_mul1(void) { return (cv_value * 1) < 70000L; }
int cv_comma(void) { return (cv_value, 1) < 70000L; }
int cv_comma_in(void) { return (cv_value, 1) < 100; }
int cv_discard(void) { cv_value; return 3; }
int cv_cond(void) { return (cv_value ? 1 : 0) < 70000L; }
int cv_cond11(void) { return (cv_value ? 1 : 1) < 70000L; }
int cv_cmpvol(void) { return (cv_value < 100) < 70000L; }
int cv_cast(void) { return (int)cv_value < 70000L; }
int cv_neg(void) { return -cv_value < 70000L; }
int cv_member(void) { return cv_s.x < 70000L; }
int cv_arrow(void) { return cv_sp->x < 70000L; }
int cv_rd_pv(void) { return *cv_pv < 70000L; }
int cv_rd_vp(void) { return *cv_vp < 70000L; }
/* A volatile read in a non-final &&/|| operand must survive an outer
   out-of-range comparison fold. */
int cv_and_nonfinal(void) { return (cv_value && 1) < 70000L; }
int cv_or_nonfinal(void) { return (cv_value || 0) < 70000L; }
int cv_not_and_nonfinal(void) { return (!(cv_value && 1)) < 70000L; }
int cv_and_gt_nonfinal(void) { return (cv_value && 1) > 70000L; }
int cv_final_and(void) { return (1 && cv_value) < 70000L; }
int cv_final_or(void) { return (0 || cv_value) < 70000L; }
int cv_deref_pcast(void) { return *(int *volatile)&cv_target < 70000L; }
