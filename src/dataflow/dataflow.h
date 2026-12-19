#ifndef CSLINT_DATAFLOW_DATAFLOW_H
#define CSLINT_DATAFLOW_DATAFLOW_H

#include "ir/ir.h"
#include "util/arena.h"
#include "util/bitset.h"

typedef enum DataflowDirection {
    DF_FORWARD,
    DF_BACKWARD,
} DataflowDirection;

typedef enum DataflowMeet {
    DF_UNION,
    DF_INTERSECTION,
} DataflowMeet;

typedef struct DataflowProblem DataflowProblem;

struct DataflowProblem {
    const char *name;
    DataflowDirection direction;
    DataflowMeet meet;
    size_t fact_bits;

    void (*boundary)(const DataflowProblem *problem, Bitset *fact);

    void (*transfer)(const DataflowProblem *problem, const IrInstr *instr, Bitset *fact);

    void (*edge)(const DataflowProblem *problem, const BasicBlock *from, const BasicBlock *to,
                 Bitset *fact);

    const void *ctx;
};

typedef struct DataflowResult {
    const IrFunction *fn;
    const DataflowProblem *problem;
    Bitset *in;
    Bitset *out;
    size_t visits;
} DataflowResult;

DataflowResult dataflow_solve(const IrFunction *fn, const DataflowProblem *problem, Arena *arena);

typedef void (*DataflowVisitor)(const IrInstr *instr, const Bitset *fact, void *data);

void dataflow_visit_block(const DataflowResult *result, const BasicBlock *block,
                          DataflowVisitor visit, void *data, Arena *arena);

#endif
