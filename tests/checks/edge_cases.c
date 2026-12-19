/* Tricky but correct constructs: none of them may produce a warning,
 * except the lines marked with expect. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct pair {
    int a, b;
};

/* Shadowing: the inner x is a different variable. */
int shadowing(int c)
{
    int x = 1;
    if (c) {
        int x;
        x = 2;
        printf("%d\n", x);
    }
    return x;
}

/* break inside a switch inside a loop leaves only the switch. */
int switch_in_loop(int n)
{
    int count = 0;
    while (n > 0) {
        switch (n % 3) {
        case 0:
            count++;
            break;
        default:
            count += 2;
        }
        n--;
    }
    return count;
}

/* Whole-struct copies count as initialization and as reads. */
struct pair swap(struct pair p)
{
    struct pair q;
    q.a = p.b;
    q.b = p.a;
    struct pair r = q;
    return r;
}

/* Comma and ternary operators. */
int comma_and_ternary(int a, int b)
{
    int lo, hi;
    lo = a < b ? a : b, hi = a < b ? b : a;
    return hi - lo;
}

/* Pointer chosen by a ternary: both allocations are freed. */
void ternary_pointer(int c)
{
    char *small = malloc(8);
    char *large = malloc(64);
    char *chosen = c ? small : large;
    if (chosen != NULL)
        chosen[0] = '\0';
    free(small);
    free(large);
}

/* Ownership handed to the caller through an output parameter. */
int make_buffer(char **out, size_t n)
{
    char *buf = malloc(n);
    if (buf == NULL)
        return -1;
    memset(buf, 0, n);
    *out = buf;
    return 0;
}

/* realloc keeps the block alive under a new pointer. */
int grow(int **items, size_t *cap)
{
    int *bigger = realloc(*items, *cap * 2 * sizeof **items);
    if (bigger == NULL)
        return -1;
    *items = bigger;
    *cap *= 2;
    return 0;
}

/* do-while(0) macro-style block and a loop that exits with return. */
int idioms(const int *v, int n)
{
    do {
        if (n <= 0)
            return 0;
    } while (0);
    for (int i = 0;; i++) {
        if (v[i] < 0)
            return i;
        if (i == n - 1)
            return -1;
    }
}

/* Reading the variable in its own initializer is a real bug. */
int self_reference(void)
{
    int depth = depth + 1; // expect: uninitialized
    return depth;
}

int main(void)
{
    struct pair p = {1, 2};
    char *buf = NULL;
    if (make_buffer(&buf, 16) == 0)
        free(buf);
    return shadowing(1) + switch_in_loop(5) + swap(p).a + comma_and_ternary(1, 2);
}
