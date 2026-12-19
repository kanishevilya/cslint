/* unused-variable, unused-but-set-variable, unused-parameter */
int unused_local(void)
{
    int never; // expect: unused-variable
    return 0;
}

int unused_with_init(void)
{
    int value = 42; // expect: unused-variable
    return 1;
}

int set_but_not_used(int n)
{
    int last; // expect: unused-but-set-variable
    for (int i = 0; i < n; i++)
        last = i;
    return n;
}

int unused_param(int used, int ignored) // expect: unused-parameter
{
    return used;
}

/* Not reported. */
int used_in_dead_code(int x)
{
    int helper = 2;
    return x;
    return helper; // expect: unreachable-code
}

int silenced(int flags)
{
    (void)flags;
    return 0;
}

int address_taken(void)
{
    int slot;
    int *p = &slot;
    *p = 1;
    return *p;
}
