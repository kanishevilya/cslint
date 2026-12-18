int f(int x)
{ // expect-error
    if (x) {
        return 1;
    return 0;
}
