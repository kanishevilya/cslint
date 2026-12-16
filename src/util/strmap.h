/*
 * Hash map from strings to pointers (open addressing, linear probing).
 *
 * Keys are not copied: the caller must keep them alive as long as the map,
 * which is natural when keys come from the same arena. Used for symbol
 * tables: typedef names, struct tags, scopes, global symbols.
 */
#ifndef CSLINT_UTIL_STRMAP_H
#define CSLINT_UTIL_STRMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "util/arena.h"

typedef struct StrMapEntry {
    const char *key;   /* NULL marks an empty slot */
    size_t key_len;
    uint32_t hash;
    void *value;
} StrMapEntry;

typedef struct StrMap {
    Arena *arena;
    StrMapEntry *entries;
    size_t capacity;   /* always a power of two (or 0) */
    size_t count;
} StrMap;

void strmap_init(StrMap *map, Arena *arena);

/* Insert or replace. */
void strmap_put(StrMap *map, const char *key, void *value);

/* Lookup by NUL-terminated key or by (pointer, length). */
bool strmap_find(const StrMap *map, const char *key, void **value_out);
bool strmap_find_n(const StrMap *map, const char *key, size_t len, void **value_out);

/* Returns the stored value or NULL if the key is absent. */
void *strmap_get(const StrMap *map, const char *key);

#endif
