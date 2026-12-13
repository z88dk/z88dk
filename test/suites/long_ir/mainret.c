/* C99 5.1.2.2.3: reaching the } that ends main returns 0. The Makefile compiles this to assembly
   with 80cc and checks that main loads 0 into HL after the call to value() and before it
   returns, so it does not return whatever value() left there. */
int value(void);

int main(void)
{
    value();
}
