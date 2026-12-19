/* unreachable-code: statements that can never run. */
#include <stdio.h>
#include <stdlib.h>

int after_return(int x)
{
    return x;
    x++; // expect: unreachable-code
    return x + 1;
}

int after_break(int n)
{
    int total = 0;
    while (n > 0) {
        total += n;
        break;
        n--; // expect: unreachable-code
    }
    return total;
}

int after_infinite_loop(void)
{
    int i = 0;
    for (;;) {
        if (++i > 10)
            return i;
    }
    puts("never"); // expect: unreachable-code
    return 0;
}

void after_exit(int code)
{
    if (code != 0) {
        exit(code);
        puts("never"); // expect: unreachable-code
    }
}

int both_branches_return(int x)
{
    if (x > 0)
        return 1;
    else
        return -1;
    return 0; // expect: unreachable-code
}

/* Not reported: dead code on purpose (if (0)) and a lone break after
 * return inside a switch. */
int intentional(int x)
{
    if (0) // expect: constant-condition
        puts("debug");
    switch (x) {
    case 1:
        return 10;
        break;
    default:
        return 0;
    }
}
