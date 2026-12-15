#include "util/arena.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARENA_DEFAULT_CHUNK_SIZE ((size_t)64 * 1024)
#define ARENA_ALIGNMENT (sizeof(max_align_t))

struct ArenaChunk {
    ArenaChunk *prev;       /* chunks form a stack: newest first */
    size_t capacity;
    size_t used;
    unsigned char data[];   /* flexible array member */
};

static ArenaChunk *chunk_new(size_t capacity, ArenaChunk *prev)
{
    ArenaChunk *chunk = malloc(sizeof(ArenaChunk) + capacity);
    if (chunk == NULL)
        fatal("out of memory (requested %zu bytes)", capacity);
    chunk->prev = prev;
    chunk->capacity = capacity;
    chunk->used = 0;
    return chunk;
}

void arena_init(Arena *arena, size_t chunk_size)
{
    arena->head = NULL;
    arena->chunk_size = chunk_size ? chunk_size : ARENA_DEFAULT_CHUNK_SIZE;
    arena->bytes_reserved = 0;
}

void arena_destroy(Arena *arena)
{
    ArenaChunk *chunk = arena->head;
    while (chunk != NULL) {
        ArenaChunk *prev = chunk->prev;
        free(chunk);
        chunk = prev;
    }
    arena->head = NULL;
    arena->bytes_reserved = 0;
}

/* Number of padding bytes needed so that (base + used + padding) is aligned. */
static size_t padding_for(const ArenaChunk *chunk)
{
    uintptr_t addr = (uintptr_t)(chunk->data + chunk->used);
    uintptr_t misalign = addr % ARENA_ALIGNMENT;
    return misalign ? ARENA_ALIGNMENT - misalign : 0;
}

void *arena_alloc(Arena *arena, size_t size)
{
    if (size == 0)
        size = 1;

    ArenaChunk *chunk = arena->head;
    if (chunk == NULL || chunk->used + padding_for(chunk) + size > chunk->capacity) {
        /* A big request gets a chunk of its own size; small ones share. */
        size_t capacity = arena->chunk_size;
        if (size + ARENA_ALIGNMENT > capacity)
            capacity = size + ARENA_ALIGNMENT;
        chunk = chunk_new(capacity, arena->head);
        arena->head = chunk;
        arena->bytes_reserved += capacity;
    }

    chunk->used += padding_for(chunk);
    void *result = chunk->data + chunk->used;
    chunk->used += size;
    memset(result, 0, size);
    return result;
}

void *arena_alloc_array(Arena *arena, size_t count, size_t elem_size)
{
    if (elem_size != 0 && count > SIZE_MAX / elem_size)
        fatal("arena allocation overflow (%zu x %zu bytes)", count, elem_size);
    return arena_alloc(arena, count * elem_size);
}

char *arena_strndup(Arena *arena, const char *s, size_t len)
{
    char *copy = arena_alloc(arena, len + 1);
    memcpy(copy, s, len);
    copy[len] = '\0';
    return copy;
}

char *arena_strdup(Arena *arena, const char *s)
{
    return arena_strndup(arena, s, strlen(s));
}

char *arena_sprintf(Arena *arena, const char *fmt, ...)
{
    /* Explicit check: also keeps GCC from warning about a NULL format
     * string when the sanitizers are enabled. */
    if (fmt == NULL)
        fatal("arena_sprintf: NULL format string");

    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (len < 0)
        fatal("arena_sprintf: invalid format string");

    char *buf = arena_alloc(arena, (size_t)len + 1);
    va_start(ap, fmt);
    vsnprintf(buf, (size_t)len + 1, fmt, ap);
    va_end(ap);
    return buf;
}

ArenaMark arena_mark(const Arena *arena)
{
    ArenaMark mark;
    mark.chunk = arena->head;
    mark.used = arena->head ? arena->head->used : 0;
    return mark;
}

void arena_reset_to(Arena *arena, ArenaMark mark)
{
    /* Free every chunk created after the mark was taken. */
    while (arena->head != NULL && arena->head != mark.chunk) {
        ArenaChunk *prev = arena->head->prev;
        arena->bytes_reserved -= arena->head->capacity;
        free(arena->head);
        arena->head = prev;
    }
    if (arena->head != NULL)
        arena->head->used = mark.used;
}
