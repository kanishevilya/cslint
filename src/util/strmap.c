#include "util/strmap.h"

#include <string.h>

/* FNV-1a: simple and good enough for identifiers. */
static uint32_t hash_bytes(const char *s, size_t len)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        h ^= (unsigned char)s[i];
        h *= 16777619u;
    }
    return h;
}

void strmap_init(StrMap *map, Arena *arena)
{
    map->arena = arena;
    map->entries = NULL;
    map->capacity = 0;
    map->count = 0;
}

/* Returns the slot holding `key`, or the empty slot where it would go. */
static StrMapEntry *find_slot(StrMapEntry *entries, size_t capacity,
                              const char *key, size_t len, uint32_t hash)
{
    size_t mask = capacity - 1;
    for (size_t i = hash & mask;; i = (i + 1) & mask) {
        StrMapEntry *e = &entries[i];
        if (e->key == NULL)
            return e;
        if (e->hash == hash && e->key_len == len && memcmp(e->key, key, len) == 0)
            return e;
    }
}

static void grow(StrMap *map)
{
    size_t new_cap = map->capacity ? map->capacity * 2 : 16;
    StrMapEntry *fresh = ARENA_NEW_ARRAY(map->arena, StrMapEntry, new_cap);
    for (size_t i = 0; i < map->capacity; i++) {
        StrMapEntry *old = &map->entries[i];
        if (old->key != NULL)
            *find_slot(fresh, new_cap, old->key, old->key_len, old->hash) = *old;
    }
    map->entries = fresh;
    map->capacity = new_cap;
}

void strmap_put(StrMap *map, const char *key, void *value)
{
    /* Keep the load factor below 3/4 so probing stays short. */
    if ((map->count + 1) * 4 > map->capacity * 3)
        grow(map);

    size_t len = strlen(key);
    uint32_t hash = hash_bytes(key, len);
    StrMapEntry *slot = find_slot(map->entries, map->capacity, key, len, hash);
    if (slot->key == NULL) {
        slot->key = key;
        slot->key_len = len;
        slot->hash = hash;
        map->count++;
    }
    slot->value = value;
}

bool strmap_find_n(const StrMap *map, const char *key, size_t len, void **value_out)
{
    if (map->capacity == 0)
        return false;
    StrMapEntry *slot = find_slot(map->entries, map->capacity, key, len, hash_bytes(key, len));
    if (slot->key == NULL)
        return false;
    if (value_out != NULL)
        *value_out = slot->value;
    return true;
}

bool strmap_find(const StrMap *map, const char *key, void **value_out)
{
    return strmap_find_n(map, key, strlen(key), value_out);
}

void *strmap_get(const StrMap *map, const char *key)
{
    void *value = NULL;
    strmap_find(map, key, &value);
    return value;
}
