#ifndef CSLINT_IR_CFG_DOT_H
#define CSLINT_IR_CFG_DOT_H

#include <stdio.h>

#include "ir/ir.h"

void cfg_write_dot_begin(FILE *out);
void cfg_write_dot_function(FILE *out, const IrFunction *fn, int cluster, Arena *arena);
void cfg_write_dot_end(FILE *out);

#endif
