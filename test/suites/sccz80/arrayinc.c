/* A sized array of an incomplete struct is diagnosed and not stored.
   An unsized extern array of that struct stays incomplete. */
struct S;
struct S a[2];
extern struct S b[];
int c[2];
