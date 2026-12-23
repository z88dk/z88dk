/* register after the type word is the parameter name.
   The same two shapes as the declspec lock. */
static unsigned named_register(unsigned register)
{
    return register;
}

static int named_reg_char(unsigned char register, unsigned char value)
{
    return register + value;
}

int main(void)
{
    if (named_register(41) != 41)
        return 1;
    if (named_reg_char(20, 3) != 23)
        return 2;
    return 0;
}
