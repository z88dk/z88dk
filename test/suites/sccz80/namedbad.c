/* Named break and continue diagnostics. Not linked. */

void name_on_if(int c)
{
on_if:
    if (c)
        for (;;)
            break on_if;
}

void name_on_decl(void)
{
    int x;

on_decl:
    int y;

    y = 1;
    x = y;
    for (;;)
        break on_decl;
}

void name_on_brace(void)
{
on_brace:
    {
        for (;;)
            break on_brace;
    }
}

void continue_switch(int x)
{
sel:
    switch (x) {
    case 0:
        continue sel;
    }
}

void not_enclosing(void)
{
    for (;;)
        break missing;
}

void after_loop(void)
{
done:
    for (;;)
        break;
    break done;
}
