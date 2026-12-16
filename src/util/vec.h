/*
 * Growable arrays allocated from an arena.
 *
 *     typedef VEC(int) IntVec;
 *     IntVec v = {0};
 *     vec_push(arena, &v, 42);
 *     for (size_t i = 0; i < v.len; i++) use(v.items[i]);
 *
 * When the array is full a new buffer twice as large is taken from the arena
 * and the elements are copied. The old buffer stays in the arena until the
 * arena itself is released, which is a deliberate trade-off: at most ~2x
 * memory overhead in exchange for never calling free() on individual arrays.
 */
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

/* Returns a buffer with room for at least one more element. */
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
