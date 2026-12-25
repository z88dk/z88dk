/* One parameter list cannot define the same tag twice. */

void same_list(struct TP { int a; } *p, struct TP { int b; } *q);
