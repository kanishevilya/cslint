#ifndef CSLINT_UTIL_BITSET_H
#define CSLINT_UTIL_BITSET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "util/arena.h"

typedef struct Bitset {
    size_t nbits;
    size_t nwords;
    uint64_t *words;
} Bitset;

Bitset bitset_new(Arena *arena, size_t nbits);
Bitset bitset_clone(Arena *arena, const Bitset *src);

void bitset_clear_all(Bitset *set);
void bitset_set_all(Bitset *set);
void bitset_set(Bitset *set, size_t bit);
void bitset_clear(Bitset *set, size_t bit);
bool bitset_test(const Bitset *set, size_t bit);

void bitset_copy(Bitset *dst, const Bitset *src);

bool bitset_union_with(Bitset *dst, const Bitset *src);
bool bitset_intersect_with(Bitset *dst, const Bitset *src);

bool bitset_equals(const Bitset *a, const Bitset *b);
bool bitset_is_empty(const Bitset *set);
size_t bitset_count(const Bitset *set);

#endif
