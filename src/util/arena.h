/*
 * Arena (region) allocator.
 *
 * All long-lived data of the analyzer (tokens, AST, IR, CFG, analysis facts)
 * is allocated from arenas. An arena hands out memory by bumping a pointer
 * inside large chunks and frees everything at once, so there is no need to
 * free individual nodes and no way to leak or double-free them.
 *
 * Marks allow temporary allocations: take a mark, allocate scratch data,
 * then roll the arena back to the mark to release everything allocated
 * after it (used to free per-function analysis data).
 */
#ifndef CSLINT_UTIL_ARENA_H
#define CSLINT_UTIL_ARENA_H

#include <stddef.h>

#include "util/common.h"

typedef struct ArenaChunk ArenaChunk;

typedef struct Arena {
    ArenaChunk *head;        /* most recent chunk, allocations come from here */
    size_t chunk_size;       /* default capacity of a new chunk */
    size_t bytes_reserved;   /* total capacity of all chunks (statistics) */
} Arena;

typedef struct ArenaMark {
    ArenaChunk *chunk;
    size_t used;
} ArenaMark;

/* chunk_size == 0 selects the default (64 KiB). */
void arena_init(Arena *arena, size_t chunk_size);
void arena_destroy(Arena *arena);

/* Returns zero-initialized memory aligned for any object type. */
void *arena_alloc(Arena *arena, size_t size);
void *arena_alloc_array(Arena *arena, size_t count, size_t elem_size);

char *arena_strndup(Arena *arena, const char *s, size_t len);
char *arena_strdup(Arena *arena, const char *s);
char *arena_sprintf(Arena *arena, const char *fmt, ...) CSLINT_PRINTF(2, 3);

ArenaMark arena_mark(const Arena *arena);
void arena_reset_to(Arena *arena, ArenaMark mark);

/* Convenience: allocate one zeroed object / array of objects of type T. */
#define ARENA_NEW(arena, T) ((T *)arena_alloc((arena), sizeof(T)))
#define ARENA_NEW_ARRAY(arena, T, n) ((T *)arena_alloc_array((arena), (n), sizeof(T)))

#endif
