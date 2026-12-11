/* An object of an empty struct type used to fail inside the IR builder with "aggregate size=0 out of int16_t slot
   range". It must say what is wrong. */
struct E {};

int main(void)
{
    struct E e;
    (void)e;
    return 0;
}
