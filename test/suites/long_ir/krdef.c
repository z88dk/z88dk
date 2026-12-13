/* [N2432, C23] A function definition with an identifier list was removed. 80cc still compiles it, as old
   code needs, but warns (-Wkr-definition, on by default, silenced by -Wno-kr-definition or --no-c23). */
int add(a, b)
	int a, b;
{
	return a + b;
}

int sub(int a, int b)
{
	return a - b;
}
