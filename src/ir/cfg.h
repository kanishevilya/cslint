#ifndef CSLINT_IR_CFG_H
#define CSLINT_IR_CFG_H

#include "ir/ir.h"

void cfg_build_edges(IrFunction *fn, Arena *arena);

void cfg_simplify(IrFunction *fn, Arena *arena);

bool *cfg_reachable_blocks(const IrFunction *fn, Arena *arena);

BlockVec cfg_reverse_postorder(const IrFunction *fn, Arena *arena);

#endif
