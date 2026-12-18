/* Declarations: qualifiers, pointers, arrays, initializers, typedefs. */
#include <stdio.h>
#include <stdlib.h>

typedef unsigned char byte;
typedef byte *byte_ptr;

static int counter;
extern int shared_value;
const char *const greeting = "hello";
int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
long long values[] = {1, 2, 3};

static inline int twice(int x) { return 2 * x; }
int sum(const int *xs, size_t n);
void print_all(const char *fmt, ...);

int sum(const int xs[], size_t n)
{
    register int total = 0;
    for (size_t i = 0; i < n; i++)
        total += xs[i];
    return total;
}

int declarations(void)
{
    unsigned int u = 1u;
    signed char c = -1;
    short s = 2;
    long l = 3L;
    unsigned long long ull = 4ULL;
    byte b = 255;
    byte_ptr bp = &b;
    int *ptrs[4], **pp = &ptrs[0];
    char buffer[64] = "text";
    static int calls = 0;
    FILE *f = NULL;
    calls++;
    (void)f;
    return twice(u + c + s + (int)l + (int)ull + *bp + counter) + (pp != NULL) + buffer[0];
}
