#ifndef CSLINT_FRONTEND_PARSER_H
#define CSLINT_FRONTEND_PARSER_H

#include "frontend/ast.h"
#include "frontend/token.h"
#include "util/diag.h"

TranslationUnit *parse_translation_unit(Arena *arena, const SourceFile *file,
                                        const TokenVec *tokens, DiagEngine *diags);

#endif
