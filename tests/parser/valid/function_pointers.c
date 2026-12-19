/* Function pointers and other parenthesized declarators. */
#include <stdlib.h>

typedef int (*binop)(int, int);

struct ops {
    int (*apply)(int);
    void (*done)(void *);
};

static int add(int a, int b) { return a + b; }

int run(binop f, int (*g)(int), struct ops *o, char (*rows)[8])
{
    int (*local)(int, int) = add;
    rows[0][1] = 'a';
    return f(1, 2) + g(3) + o->apply(4) + local(5, 6) + (int)sizeof(int (*)(void));
}

static int compare(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

void sort(int *v, size_t n)
{
    qsort(v, n, sizeof *v, compare);
}
