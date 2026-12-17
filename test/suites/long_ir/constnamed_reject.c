/* N3833 is one of the C2y features --reject can turn off. Off, a const integer is an ordinary object again, so it
 * cannot size a file-scope array, but an explicit constexpr still can.
 */
#if defined(T_IMPLICIT)
static const int count = 4;
static int a[count];
#elif defined(T_EXPLICIT)
static constexpr int count = 4;
static int a[count];
#endif

int probe(void)
{
    return sizeof a;
}
