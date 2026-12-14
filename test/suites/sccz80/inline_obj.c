/* inline on an object is a diagnostic. This file is not run. */

inline int obj;
int inline obj_after;
static inline int obj_static;
extern inline int obj_extern;
inline int *obj_ptr;
inline int obj_arr[2];
inline int (*obj_fp)(int);
inline int obj_a, obj_b;
int inline declared(void), notfn;
