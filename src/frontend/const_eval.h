#ifndef CSLINT_FRONTEND_CONST_EVAL_H
#define CSLINT_FRONTEND_CONST_EVAL_H

#include <stdbool.h>

#include "frontend/ast.h"

bool const_eval_int(const Expr *expr, const StrMap *symbols, long long *out);

#endif
