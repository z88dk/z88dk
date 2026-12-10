/* [C2y, Slay Some Earthly Demons XVI] The value of an lvalue of incomplete type, other than an array, is never
   needed, though its address can be. The file builds as it is; -DCASE=1 asks for the value and is rejected. */
struct opaque;
extern struct opaque *p;

struct opaque *same(void)
{
	return &*p;
}

#ifdef CASE
void value(void)
{
	(void)*p;
}
#endif
