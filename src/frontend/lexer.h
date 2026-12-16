/*
 * Lexer: turns source text into a flat array of tokens.
 *
 * Preprocessor directives (lines starting with '#') are skipped entirely,
 * so test programs can include system headers and still be compiled by GCC.
 */
#ifndef CSLINT_FRONTEND_LEXER_H
#define CSLINT_FRONTEND_LEXER_H

#include <stdbool.h>

#include "frontend/token.h"
#include "util/diag.h"

/* Appends all tokens of `file` to `out`, terminated by a TOK_EOF token.
 * Returns false after reporting an error (unterminated comment, bad char). */
bool lex_file(Arena *arena, const SourceFile *file, DiagEngine *diags, TokenVec *out);

#endif
