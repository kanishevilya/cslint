#ifndef CSLINT_UTIL_STRMAP_H
#define CSLINT_UTIL_STRMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "util/arena.h"

typedef struct StrMapEntry {
    const char *key;
    size_t key_len;
    uint32_t hash;
    void *value;
} StrMapEntry;

typedef struct StrMap {
    Arena *arena;
    StrMapEntry *entries;
    size_t capacity;
    size_t count;
} StrMap;

void strmap_init(StrMap *map, Arena *arena);

void strmap_put(StrMap *map, const char *key, void *value);

bool strmap_find(const StrMap *map, const char *key, void **value_out);
bool strmap_find_n(const StrMap *map, const char *key, size_t len, void **value_out);

void *strmap_get(const StrMap *map, const char *key);

#endif
