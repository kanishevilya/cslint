/* Header for local_include.c: cslint reads it because it is included with
 * quotes. Problems inside the header itself are not reported. */
#ifndef LOCAL_HEADER_H
#define LOCAL_HEADER_H

#include <stddef.h>

typedef struct buffer {
    char *data;
    size_t size;
} Buffer;

Buffer *buffer_new(size_t size);

static inline size_t buffer_size(const Buffer *b)
{
    int unused_in_header;
    return b->size;
}

#endif
