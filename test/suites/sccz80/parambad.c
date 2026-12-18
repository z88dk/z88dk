/* The name is not in scope inside its own bound.
   A non-constant bound is a variable-length array (vla_param.c). */

int own_bound(char buf[sizeof buf]);
