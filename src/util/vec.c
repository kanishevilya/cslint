#include "util/vec.h"

#include <string.h>

void *vec_grow_(Arena *arena, void *items, size_t len, size_t *cap, size_t elem_size)
{
    size_t new_cap = *cap ? *cap * 2 : 8;
    void *fresh = arena_alloc_array(arena, new_cap, elem_size);
    if (len > 0)
        memcpy(fresh, items, len * elem_size);
    *cap = new_cap;
    return fresh;
}
