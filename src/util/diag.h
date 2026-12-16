/*
 * Diagnostics: collecting and printing warnings and errors.
 *
 * Analyses never print directly. They emit diagnostics into a DiagEngine,
 * which sorts them by position and prints them in a GCC-like format:
 *
 *   file.c:7:12: warning: 'x' may be used uninitialized [-Wmaybe-uninitialized]
 *       7 |     return x;
 *         |            ^
 *   file.c:3:9: note: 'x' declared here
 */
#ifndef CSLINT_UTIL_DIAG_H
#define CSLINT_UTIL_DIAG_H

#include <stdbool.h>
#include <stdio.h>

#include "util/arena.h"
#include "util/source.h"
#include "util/vec.h"

typedef enum Severity {
    SEV_NOTE,
    SEV_WARNING,
    SEV_ERROR,
} Severity;

typedef enum DiagFormat {
    DIAG_FORMAT_FULL,    /* message + source line + caret + notes */
    DIAG_FORMAT_BRIEF,   /* one line per diagnostic (used by the tests) */
} DiagFormat;

typedef struct DiagNote {
    SrcLoc loc;
    const char *message;
} DiagNote;

typedef VEC(DiagNote) DiagNoteVec;

typedef struct Diagnostic {
    const SourceFile *file;
    Severity severity;
    SrcLoc loc;
    const char *check;      /* name of the check, e.g. "uninitialized"; may be NULL */
    const char *message;
    DiagNoteVec notes;
    size_t seq;             /* emission order, keeps sorting stable */
} Diagnostic;

typedef VEC(Diagnostic *) DiagnosticVec;

typedef struct DiagEngine {
    Arena *arena;
    DiagnosticVec pending;  /* not yet printed */
    DiagFormat format;
    bool use_color;
    size_t next_seq;
    size_t warning_count;   /* totals over the whole run */
    size_t error_count;
} DiagEngine;

void diag_init(DiagEngine *engine, Arena *arena);

Diagnostic *diag_emit(DiagEngine *engine, const SourceFile *file, Severity severity,
                      SrcLoc loc, const char *check, const char *fmt, ...)
    CSLINT_PRINTF(6, 7);

void diag_note(DiagEngine *engine, Diagnostic *diag, SrcLoc loc, const char *fmt, ...)
    CSLINT_PRINTF(4, 5);

/* Sorts pending diagnostics by position, prints them and clears the list. */
void diag_flush(DiagEngine *engine, FILE *out);

#endif
