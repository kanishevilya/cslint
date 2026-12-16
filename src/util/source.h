/*
 * Source files and positions inside them.
 */
#ifndef CSLINT_UTIL_SOURCE_H
#define CSLINT_UTIL_SOURCE_H

#include <stddef.h>

#include "util/arena.h"

/* 1-based line and column. line == 0 means "no location". Columns count
 * bytes, so a tab is one column (this is what GCC does as well). */
typedef struct SrcLoc {
    int line;
    int col;
} SrcLoc;

#define SRCLOC_NONE ((SrcLoc){0, 0})

typedef struct SourceFile {
    const char *path;
    const char *text;          /* NUL-terminated contents */
    size_t length;
    size_t *line_starts;       /* byte offset of every line start */
    size_t line_count;
} SourceFile;

/* Reads a file into the arena. Returns NULL and sets *error_out to a
 * human-readable reason (strerror) on failure. */
SourceFile *source_load(Arena *arena, const char *path, const char **error_out);

/* Wraps an in-memory string (used by tests and the "-" stdin path). */
SourceFile *source_from_string(Arena *arena, const char *name, const char *text, size_t length);

/* Returns a pointer to the beginning of the line (without the trailing
 * newline) and its length, or NULL if the line does not exist. */
const char *source_line(const SourceFile *file, int line, size_t *len_out);

#endif
