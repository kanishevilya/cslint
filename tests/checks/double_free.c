/* double-free */
#include <stdio.h>
#include <stdlib.h>

void twice(void)
{
    char *p = malloc(8);
    free(p);
    free(p); // expect: double-free
}

void on_one_path(int c)
{
    char *p = malloc(8);
    if (c)
        free(p);
    free(p); // expect: double-free
}

void close_twice(void)
{
    FILE *f = fopen("out.txt", "w");
    if (f == NULL)
        return;
    fclose(f);
    fclose(f); // expect: double-free
}

/* Not reported. */
void reassigned(void)
{
    char *p = malloc(8);
    free(p);
    p = malloc(16);
    free(p);
}

void freed_in_loop(int n)
{
    for (int i = 0; i < n; i++) {
        char *chunk = malloc(32);
        free(chunk);
    }
}

void free_null(void)
{
    char *p = NULL;
    free(p);
    free(p);
}
