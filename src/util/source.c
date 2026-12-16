#include "util/source.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "util/vec.h"

typedef VEC(size_t) OffsetVec;

static void index_lines(Arena *arena, SourceFile *file)
{
    OffsetVec starts = {0};
    vec_push(arena, &starts, (size_t)0);
    for (size_t i = 0; i < file->length; i++) {
        if (file->text[i] == '\n' && i + 1 < file->length)
            vec_push(arena, &starts, i + 1);
    }
    file->line_starts = starts.items;
    file->line_count = starts.len;
}

SourceFile *source_from_string(Arena *arena, const char *name, const char *text, size_t length)
{
    SourceFile *file = ARENA_NEW(arena, SourceFile);
    file->path = arena_strdup(arena, name);
    file->text = arena_strndup(arena, text, length);
    file->length = length;
    index_lines(arena, file);
    return file;
}

/* Reads a whole stream into an arena buffer. */
static char *read_stream(Arena *arena, FILE *fp, size_t *len_out)
{
    size_t cap = 4096, len = 0;
    char *buf = arena_alloc(arena, cap);
    for (;;) {
        if (len + 1 >= cap) {
            char *bigger = arena_alloc(arena, cap * 2);
            memcpy(bigger, buf, len);
            buf = bigger;
            cap *= 2;
        }
        size_t n = fread(buf + len, 1, cap - len - 1, fp);
        len += n;
        if (n == 0)
            break;
    }
    buf[len] = '\0';
    *len_out = len;
    return buf;
}

SourceFile *source_load(Arena *arena, const char *path, const char **error_out)
{
    bool from_stdin = strcmp(path, "-") == 0;
    FILE *fp = from_stdin ? stdin : fopen(path, "rb");
    if (fp == NULL) {
        *error_out = strerror(errno);
        return NULL;
    }

    size_t length = 0;
    char *text = read_stream(arena, fp, &length);
    bool failed = ferror(fp) != 0;
    if (!from_stdin)
        fclose(fp);
    if (failed) {
        *error_out = "read error";
        return NULL;
    }

    SourceFile *file = ARENA_NEW(arena, SourceFile);
    file->path = from_stdin ? "<stdin>" : arena_strdup(arena, path);
    file->text = text;
    file->length = length;
    index_lines(arena, file);
    return file;
}

const char *source_line(const SourceFile *file, int line, size_t *len_out)
{
    if (line < 1 || (size_t)line > file->line_count)
        return NULL;
    size_t start = file->line_starts[line - 1];
    size_t end = start;
    while (end < file->length && file->text[end] != '\n')
        end++;
    if (end > start && file->text[end - 1] == '\r')
        end--;                                   /* tolerate CRLF files */
    *len_out = end - start;
    return file->text + start;
}
