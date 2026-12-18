#ifndef CSLINT_UTIL_VEC_H
#define CSLINT_UTIL_VEC_H

#include <stddef.h>

#include "util/arena.h"

#define VEC(T)       \
    struct {         \
        T *items;    \
        size_t len;  \
        size_t cap;  \
    }

void *vec_grow_(Arena *arena, void *items, size_t len, size_t *cap, size_t elem_size);

#define vec_push(arena, v, item)                                                 \
    do {                                                                         \
        if ((v)->len == (v)->cap)                                                \
            (v)->items = vec_grow_((arena), (v)->items, (v)->len, &(v)->cap,     \
                                   sizeof(*(v)->items));                         \
        (v)->items[(v)->len++] = (item);                                         \
    } while (0)

#define vec_last(v) ((v)->items[(v)->len - 1])
#define vec_clear(v) ((v)->len = 0)

#endif
