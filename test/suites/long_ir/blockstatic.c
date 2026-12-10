/* [C2y, Slay Some Earthly Demons I] A function declared in a block takes no storage class but extern.
   The file builds as it is (a plain and an extern declaration in a block, and a static object);
   -DCASE=1 declares a function static in a block and must be rejected. */
int user(void)
{
	int plain(void);
	extern int helper(void);
	static int counter = 1;

	return counter;
}

#ifdef CASE
void block_static(void)
{
	static void hidden(void);
}
#endif
