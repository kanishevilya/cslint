struct point { int x, y; };

int f(void)
{
    return (struct point){1, 2}.x; // expect-error
}
