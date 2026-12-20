enum E { A, B };

const enum E ce = A;

void f(void)
{
    const enum E local = B;

    ce = B;
    local = A;
}
