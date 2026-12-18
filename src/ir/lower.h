#ifndef CSLINT_IR_LOWER_H
#define CSLINT_IR_LOWER_H

#include "frontend/ast.h"
#include "ir/ir.h"

IrFunction *lower_function(Arena *arena, const TranslationUnit *unit, const FuncDef *def);

#endif
