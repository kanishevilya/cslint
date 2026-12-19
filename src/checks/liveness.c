#include "checks/checks.h"
#include "dataflow/dataflow.h"

static void live_boundary(const DataflowProblem *problem, Bitset *fact)
{
    const IrFunction *fn = problem->ctx;
    bitset_clear_all(fact);
    for (size_t v = 0; v < fn->vars.len; v++)
        if (fn->vars.items[v].flags & VAR_STATIC)
            bitset_set(fact, v);
}

static void live_transfer(const DataflowProblem *problem, const IrInstr *instr, Bitset *fact)
{
    (void)problem;
    if (ir_defines_fully(instr) || instr->op == IR_DECL)
        bitset_clear(fact, (size_t)instr->dst);
    for (size_t u = 0; u < instr->use_count; u++)
        bitset_set(fact, (size_t)instr->uses[u]);
}

static bool is_reportable(const IrVar *var)
{
    if (var->flags & (VAR_TEMP | VAR_GLOBAL | VAR_STATIC | VAR_ADDR_TAKEN))
        return false;
    return !type_is_aggregate(var->type);
}

typedef struct DeadStoreScan {
    AnalysisContext *ctx;
    const bool *read_anywhere;
} DeadStoreScan;

static void visit_instr(const IrInstr *instr, const Bitset *live_after, void *data)
{
    DeadStoreScan *scan = data;
    if (!ir_defines_fully(instr))
        return;
    const IrVar *var = ir_var(scan->ctx->fn, instr->dst);
    if (!is_reportable(var) || bitset_test(live_after, (size_t)instr->dst))
        return;
    if (!scan->read_anywhere[instr->dst] && !(var->flags & VAR_PARAM))
        return;
    if (instr->flags & IR_FLAG_DECL_INIT) {
        if (instr->flags & IR_FLAG_CONST_INIT)
            return;
        check_report(scan->ctx, CHECK_DEAD_STORE, instr->loc,
                     "'%s' is initialized with a value that is never used", var->name);
        return;
    }
    check_report(scan->ctx, CHECK_DEAD_STORE, instr->loc,
                 "value assigned to '%s' is never used", var->name);
}

void pass_liveness(AnalysisContext *ctx)
{
    const IrFunction *fn = ctx->fn;
    if (fn->vars.len == 0)
        return;

    DataflowProblem problem = {0};
    problem.name = "liveness";
    problem.direction = DF_BACKWARD;
    problem.meet = DF_UNION;
    problem.fact_bits = fn->vars.len;
    problem.boundary = live_boundary;
    problem.transfer = live_transfer;
    problem.ctx = fn;

    DataflowResult result = dataflow_solve(fn, &problem, ctx->arena);

    DeadStoreScan scan = {ctx, check_vars_read(fn, ctx->arena)};
    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        if (ctx->reachable[block->id])
            dataflow_visit_block(&result, block, visit_instr, &scan, ctx->arena);
    }
}
