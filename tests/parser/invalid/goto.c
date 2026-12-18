int f(int x)
{
    if (x)
        goto done; // expect-error
    return 1;
}
