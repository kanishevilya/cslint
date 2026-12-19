/* Types and prototypes come from a local header. */
#include <stdlib.h>
#include "local_header.h"

size_t total_size(Buffer *a, Buffer *b)
{
    size_t total;
    if (a != NULL)
        total = buffer_size(a);
    if (b != NULL)
        total += buffer_size(b); // expect: maybe-uninitialized
    return total;
}

int make(void)
{
    Buffer *b = buffer_new(16);
    char *scratch = malloc(8);
    if (b == NULL)
        return -1; // expect: leak
    free(scratch);
    return 0;
}
