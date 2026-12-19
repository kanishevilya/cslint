/* dead-store: values that are overwritten or never read. */
#include <stdio.h>

int compute(void);

int overwritten(void)
{
    int x = compute(); // expect: dead-store
    x = 5;
    return x;
}

int last_assignment_unused(int n)
{
    int y;
    y = n * 2;
    printf("%d\n", y);
    y = n * 3; // expect: dead-store
    return n;
}

int parameter_overwritten(int p)
{
    p = 10; // expect: dead-store
    return 0;
}

int in_branch(int c)
{
    int r = 1;
    if (c)
        r = 2; // expect: dead-store
    r = 3;
    return r;
}

/* Not reported. */
int defensive_init(int n)
{
    int total = 0;
    total = n + 1;
    return total;
}

int loop_carried(int n)
{
    int acc = 1;
    for (int i = 0; i < n; i++)
        acc = acc * 2;
    return acc;
}

int counter(void)
{
    static int calls = 0;
    calls++;
    return 1;
}

int through_pointer(void)
{
    int v = compute();
    int *p = &v;
    v = 4;
    return *p;
}
