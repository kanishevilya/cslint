int apply(int (*fn)(int), int x) // expect-error
{
    return fn(x);
}
