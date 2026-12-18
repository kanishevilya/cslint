#ifndef CSLINT_UTIL_ARENA_H
#define CSLINT_UTIL_ARENA_H

#include <stddef.h>

#include "util/common.h"

typedef struct ArenaChunk ArenaChunk;

typedef struct Arena {
    ArenaChunk *head;
    size_t chunk_size;
    size_t bytes_reserved;
} Arena;

typedef struct ArenaMark {
    ArenaChunk *chunk;
    size_t used;
} ArenaMark;

void arena_init(Arena *arena, size_t chunk_size);
void arena_destroy(Arena *arena);

void *arena_alloc(Arena *arena, size_t size);
void *arena_alloc_array(Arena *arena, size_t count, size_t elem_size);

char *arena_strndup(Arena *arena, const char *s, size_t len);
char *arena_strdup(Arena *arena, const char *s);
char *arena_sprintf(Arena *arena, const char *fmt, ...) CSLINT_PRINTF(2, 3);

ArenaMark arena_mark(const Arena *arena);
void arena_reset_to(Arena *arena, ArenaMark mark);

#define ARENA_NEW(arena, T) ((T *)arena_alloc((arena), sizeof(T)))
#define ARENA_NEW_ARRAY(arena, T, n) ((T *)arena_alloc_array((arena), (n), sizeof(T)))

#endif
