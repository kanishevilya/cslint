/* Expressions are broken into three-address instructions. */
int expressions(int a, int b, int c)
{
    int x = a + b * c;
    int y = -x;
    x += 2;
    y = x++ + ++y;
    return x > y ? x : y;
}
