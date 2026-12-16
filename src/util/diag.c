#include "util/diag.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ANSI escape sequences, same palette as GCC. */
#define COLOR_RESET   "\033[0m"
#define COLOR_BOLD    "\033[1m"
#define COLOR_RED     "\033[1;31m"
#define COLOR_MAGENTA "\033[1;35m"
#define COLOR_CYAN    "\033[1;36m"
#define COLOR_GREEN   "\033[1;32m"

void diag_init(DiagEngine *engine, Arena *arena)
{
    memset(engine, 0, sizeof(*engine));
    engine->arena = arena;
    engine->format = DIAG_FORMAT_FULL;
}

static char *format_message(Arena *arena, const char *fmt, va_list ap)
{
    if (fmt == NULL)
        fatal("diagnostic: NULL format string");

    va_list copy;
    va_copy(copy, ap);
    int len = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    if (len < 0)
        fatal("diagnostic: invalid format string");
    char *buf = arena_alloc(arena, (size_t)len + 1);
    vsnprintf(buf, (size_t)len + 1, fmt, ap);
    return buf;
}

Diagnostic *diag_emit(DiagEngine *engine, const SourceFile *file, Severity severity,
                      SrcLoc loc, const char *check, const char *fmt, ...)
{
    Diagnostic *diag = ARENA_NEW(engine->arena, Diagnostic);
    diag->file = file;
    diag->severity = severity;
    diag->loc = loc;
    diag->check = check;
    diag->seq = engine->next_seq++;

    va_list ap;
    va_start(ap, fmt);
    diag->message = format_message(engine->arena, fmt, ap);
    va_end(ap);

    if (severity == SEV_WARNING)
        engine->warning_count++;
    else if (severity == SEV_ERROR)
        engine->error_count++;

    vec_push(engine->arena, &engine->pending, diag);
    return diag;
}

void diag_note(DiagEngine *engine, Diagnostic *diag, SrcLoc loc, const char *fmt, ...)
{
    DiagNote note;
    note.loc = loc;
    va_list ap;
    va_start(ap, fmt);
    note.message = format_message(engine->arena, fmt, ap);
    va_end(ap);
    vec_push(engine->arena, &diag->notes, note);
}

static int compare_diagnostics(const void *lhs, const void *rhs)
{
    const Diagnostic *a = *(const Diagnostic *const *)lhs;
    const Diagnostic *b = *(const Diagnostic *const *)rhs;
    if (a->loc.line != b->loc.line)
        return a->loc.line < b->loc.line ? -1 : 1;
    if (a->loc.col != b->loc.col)
        return a->loc.col < b->loc.col ? -1 : 1;
    return a->seq < b->seq ? -1 : (a->seq > b->seq);
}

static const char *paint(const DiagEngine *engine, const char *color)
{
    return engine->use_color ? color : "";
}

static void print_header(const DiagEngine *engine, FILE *out, const SourceFile *file,
                         SrcLoc loc, Severity severity, const char *message, const char *check)
{
    static const char *const names[] = {"note", "warning", "error"};
    static const char *const colors[] = {COLOR_CYAN, COLOR_MAGENTA, COLOR_RED};

    fprintf(out, "%s%s:", paint(engine, COLOR_BOLD), file ? file->path : "cslint");
    if (loc.line > 0)
        fprintf(out, "%d:%d:", loc.line, loc.col);
    fprintf(out, " %s%s:%s %s", paint(engine, colors[severity]), names[severity],
            paint(engine, COLOR_RESET), message);
    if (check != NULL)
        fprintf(out, " [%s-W%s%s]", paint(engine, colors[severity]), check,
                paint(engine, COLOR_RESET));
    fputc('\n', out);
}

/* Prints the source line and a caret under the column:
 *    12 |     return x;
 *       |            ^
 */
static void print_snippet(const DiagEngine *engine, FILE *out, const SourceFile *file, SrcLoc loc)
{
    size_t len = 0;
    const char *line = file && loc.line > 0 ? source_line(file, loc.line, &len) : NULL;
    if (line == NULL)
        return;

    fprintf(out, "%5d | %.*s\n", loc.line, (int)len, line);
    fprintf(out, "      | ");
    /* Reproduce tabs so the caret lines up with the text above. */
    for (int i = 0; i + 1 < loc.col && (size_t)i < len; i++)
        fputc(line[i] == '\t' ? '\t' : ' ', out);
    fprintf(out, "%s^%s\n", paint(engine, COLOR_GREEN), paint(engine, COLOR_RESET));
}

void diag_flush(DiagEngine *engine, FILE *out)
{
    DiagnosticVec *list = &engine->pending;
    if (list->len > 1)
        qsort(list->items, list->len, sizeof(list->items[0]), compare_diagnostics);

    for (size_t i = 0; i < list->len; i++) {
        const Diagnostic *d = list->items[i];
        print_header(engine, out, d->file, d->loc, d->severity, d->message, d->check);
        if (engine->format == DIAG_FORMAT_BRIEF)
            continue;
        print_snippet(engine, out, d->file, d->loc);
        for (size_t n = 0; n < d->notes.len; n++) {
            const DiagNote *note = &d->notes.items[n];
            print_header(engine, out, d->file, note->loc, SEV_NOTE, note->message, NULL);
            print_snippet(engine, out, d->file, note->loc);
        }
    }
    vec_clear(list);
}
