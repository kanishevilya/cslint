#ifndef CSLINT_FRONTEND_LEXER_H
#define CSLINT_FRONTEND_LEXER_H

#include <stdbool.h>

#include "frontend/token.h"
#include "util/diag.h"

typedef struct LexOptions {
    const char *const *include_dirs;
    size_t include_dir_count;
} LexOptions;

bool lex_file(Arena *arena, const SourceFile *file, DiagEngine *diags, const LexOptions *options,
              TokenVec *out);

#endif
