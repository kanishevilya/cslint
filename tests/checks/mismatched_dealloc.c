/* mismatched-dealloc */
#include <stdio.h>
#include <stdlib.h>

void free_a_file(void)
{
    FILE *f = fopen("a.txt", "r");
    if (f != NULL)
        free(f); // expect: mismatched-dealloc
}

void fclose_memory(void)
{
    char *buf = malloc(10);
    if (buf)
        fclose((FILE *)buf); // expect: mismatched-dealloc
}

/* Not reported. */
void correct(void)
{
    FILE *f = fopen("a.txt", "r");
    char *buf = malloc(10);
    if (f != NULL)
        fclose(f);
    free(buf);
}
