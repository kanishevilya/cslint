/* Every kind of expression the parser understands. */
#include <stddef.h>

int expressions(int a, int b, int *p, char **argv)
{
    int r = a + b * 2 - (a - b) / 3 % 4;
    r = a << 2 | b >> 1 & 0xFF ^ ~a;
    r += a < b && b <= 3 || !(a >= b) && a != b && a == 1;
    r -= -a + +b;
    r *= *p;
    r /= sizeof(int) + sizeof r + sizeof(char *);
    r = a > b ? a : b > 0 ? b : 0;
    r = (int)'a' + '\n' + '\x41' + '\0';
    r = (a++, ++b, a--, --b);
    r = argv[0][1] + p[2];
    p = &r;
    r <<= 1; r >>= 1; r &= 7; r |= 8; r ^= 1; r %= 5;
    double d = 1.5e3 + .25 + 3.0f;
    unsigned long big = 123456789UL + 07 + 0x10u;
    const char *s = "adjacent " "strings";
    return r + (int)d + (int)big + (s != NULL);
}
