#ifndef CSLINT_FRONTEND_LEXER_H
#define CSLINT_FRONTEND_LEXER_H

#include <stdbool.h>

#include "frontend/token.h"
#include "util/diag.h"

bool lex_file(Arena *arena, const SourceFile *file, DiagEngine *diags, TokenVec *out);

#endif
