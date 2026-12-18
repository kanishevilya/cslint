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
    DIAG_FORMAT_FULL,
    DIAG_FORMAT_BRIEF,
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
    const char *check;
    const char *message;
    DiagNoteVec notes;
    size_t seq;
} Diagnostic;

typedef VEC(Diagnostic *) DiagnosticVec;

typedef struct DiagEngine {
    Arena *arena;
    DiagnosticVec pending;
    DiagFormat format;
    bool use_color;
    size_t next_seq;
    size_t warning_count;
    size_t error_count;
} DiagEngine;

void diag_init(DiagEngine *engine, Arena *arena);

Diagnostic *diag_emit(DiagEngine *engine, const SourceFile *file, Severity severity,
                      SrcLoc loc, const char *check, const char *fmt, ...)
    CSLINT_PRINTF(6, 7);

void diag_note(DiagEngine *engine, Diagnostic *diag, SrcLoc loc, const char *fmt, ...)
    CSLINT_PRINTF(4, 5);

void diag_flush(DiagEngine *engine, FILE *out);

#endif
