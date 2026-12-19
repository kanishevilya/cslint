/* uninitialized / maybe-uninitialized */
#include <stdlib.h>

int never_assigned(void)
{
    int x;
    return x; // expect: uninitialized
}

int one_branch(int c)
{
    int x;
    if (c)
        x = 1;
    return x; // expect: maybe-uninitialized
}

int in_loop(const int *v, int n)
{
    int sum;
    for (int i = 0; i < n; i++)
        sum += v[i]; // expect: maybe-uninitialized
    return sum;
}

int self_init(void)
{
    int k = k + 1; // expect: uninitialized
    return k;
}

int array_read(void)
{
    int a[4];
    return a[2]; // expect: uninitialized
}

int fresh_each_iteration(int n)
{
    int total = 0;
    while (n-- > 0) {
        int step;
        if (n % 2)
            step = 2;
        total += step; // expect: maybe-uninitialized
    }
    return total;
}

/* Not reported. */
int both_branches(int c)
{
    int x;
    if (c)
        x = 1;
    else
        x = 2;
    return x;
}

int through_pointer(void)
{
    int value;
    int *p = &value;
    *p = 3;
    return value;
}

int partial_struct(void)
{
    struct { int a, b; } s;
    s.a = 1;
    return s.a;
}

int loop_init(void)
{
    int a[3];
    for (int i = 0; i < 3; i++)
        a[i] = i;
    return a[0];
}

int sizeof_is_not_a_read(void)
{
    int *p;
    p = malloc(sizeof *p);
    if (p == NULL)
        return 0;
    *p = 1;
    int v = *p;
    free(p);
    return v;
}

int cast_to_void(void)
{
    int unused;
    (void)unused;
    return 0;
}
