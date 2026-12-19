/* constant-condition, infinite-loop */
#include <stdio.h>

enum { DEBUG = 0, VERBOSE = 1 };

void constants(int x)
{
    if (DEBUG) // expect: constant-condition
        printf("debug\n");
    if (VERBOSE && x) /* not constant: depends on x */
        printf("%d\n", x);
    if (1) // expect: constant-condition
        x++;
    while (0) // expect: constant-condition
        x--;
    for (; 2 > 3;) // expect: constant-condition
        x++;
    printf("%d\n", x);
}

void spin(void)
{
    int ticks = 0;
    while (1) { // expect: infinite-loop
        ticks++;
    }
}

void spin_do(int x)
{
    do {
        x++;
    } while (1); // expect: infinite-loop
}

/* Not reported: idioms with a way out. */
int find(const int *v, int n, int key)
{
    int i = 0;
    while (1) {
        if (i == n)
            return -1;
        if (v[i] == key)
            break;
        i++;
    }
    for (;;) {
        if (i > 0)
            break;
        i++;
    }
    do {
        i++;
    } while (0);
    return i;
}
