/* Branches remember when they compare a pointer with NULL. */
#include <stdlib.h>

int null_tests(char *p)
{
    char *q;
    if ((q = malloc(8)) == NULL)
        return 1;
    if (!p) {
        free(q);
        exit(2);
    }
    free(q);
    return 0;
}
