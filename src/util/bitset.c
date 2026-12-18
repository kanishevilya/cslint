#include "util/bitset.h"

#include <assert.h>
#include <string.h>

#define WORD_BITS 64

Bitset bitset_new(Arena *arena, size_t nbits)
{
    Bitset set;
    set.nbits = nbits;
    set.nwords = (nbits + WORD_BITS - 1) / WORD_BITS;
    set.words = set.nwords ? ARENA_NEW_ARRAY(arena, uint64_t, set.nwords) : NULL;
    return set;
}

Bitset bitset_clone(Arena *arena, const Bitset *src)
{
    Bitset set = bitset_new(arena, src->nbits);
    bitset_copy(&set, src);
    return set;
}

void bitset_clear_all(Bitset *set)
{
    if (set->nwords)
        memset(set->words, 0, set->nwords * sizeof(uint64_t));
}

void bitset_set_all(Bitset *set)
{
    if (set->nwords == 0)
        return;
    memset(set->words, 0xff, set->nwords * sizeof(uint64_t));
    size_t tail = set->nbits % WORD_BITS;
    if (tail != 0)
        set->words[set->nwords - 1] = (UINT64_C(1) << tail) - 1;
}

void bitset_set(Bitset *set, size_t bit)
{
    assert(bit < set->nbits);
    set->words[bit / WORD_BITS] |= UINT64_C(1) << (bit % WORD_BITS);
}

void bitset_clear(Bitset *set, size_t bit)
{
    assert(bit < set->nbits);
    set->words[bit / WORD_BITS] &= ~(UINT64_C(1) << (bit % WORD_BITS));
}

bool bitset_test(const Bitset *set, size_t bit)
{
    assert(bit < set->nbits);
    return (set->words[bit / WORD_BITS] >> (bit % WORD_BITS)) & 1u;
}

void bitset_copy(Bitset *dst, const Bitset *src)
{
    assert(dst->nbits == src->nbits);
    if (dst->nwords)
        memcpy(dst->words, src->words, dst->nwords * sizeof(uint64_t));
}

bool bitset_union_with(Bitset *dst, const Bitset *src)
{
    assert(dst->nbits == src->nbits);
    bool changed = false;
    for (size_t i = 0; i < dst->nwords; i++) {
        uint64_t merged = dst->words[i] | src->words[i];
        changed |= merged != dst->words[i];
        dst->words[i] = merged;
    }
    return changed;
}

bool bitset_intersect_with(Bitset *dst, const Bitset *src)
{
    assert(dst->nbits == src->nbits);
    bool changed = false;
    for (size_t i = 0; i < dst->nwords; i++) {
        uint64_t merged = dst->words[i] & src->words[i];
        changed |= merged != dst->words[i];
        dst->words[i] = merged;
    }
    return changed;
}

bool bitset_equals(const Bitset *a, const Bitset *b)
{
    assert(a->nbits == b->nbits);
    return a->nwords == 0 || memcmp(a->words, b->words, a->nwords * sizeof(uint64_t)) == 0;
}

bool bitset_is_empty(const Bitset *set)
{
    for (size_t i = 0; i < set->nwords; i++)
        if (set->words[i] != 0)
            return false;
    return true;
}

size_t bitset_count(const Bitset *set)
{
    size_t count = 0;
    for (size_t i = 0; i < set->nwords; i++)
        for (uint64_t w = set->words[i]; w != 0; w &= w - 1)
            count++;
    return count;
}
