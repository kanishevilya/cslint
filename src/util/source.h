#ifndef CSLINT_UTIL_SOURCE_H
#define CSLINT_UTIL_SOURCE_H

#include <stddef.h>

#include "util/arena.h"

typedef struct SrcLoc {
    int line;
    int col;
} SrcLoc;

#define SRCLOC_NONE ((SrcLoc){0, 0})

typedef struct SourceFile {
    const char *path;
    const char *text;
    size_t length;
    size_t *line_starts;
    size_t line_count;
} SourceFile;

SourceFile *source_load(Arena *arena, const char *path, const char **error_out);

SourceFile *source_from_string(Arena *arena, const char *name, const char *text, size_t length);

const char *source_line(const SourceFile *file, int line, size_t *len_out);

#endif
