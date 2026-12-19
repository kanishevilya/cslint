#include "checks/checks.h"
#include "dataflow/dataflow.h"

static bool is_tracked(const IrVar *var)
{
    return !(var->flags & (VAR_PARAM | VAR_GLOBAL | VAR_STATIC | VAR_TEMP | VAR_ADDR_TAKEN));
}

static void init_boundary(const DataflowProblem *problem, Bitset *fact)
{
    const IrFunction *fn = problem->ctx;
    bitset_clear_all(fact);
    for (size_t v = 0; v < fn->vars.len; v++)
        if (!is_tracked(&fn->vars.items[v]))
            bitset_set(fact, v);
}

static void init_transfer(const DataflowProblem *problem, const IrInstr *instr, Bitset *fact)
{
    (void)problem;
    if (instr->op == IR_DECL) {
        bitset_clear(fact, (size_t)instr->dst);
        return;
    }
    if (instr->dst >= 0)
        bitset_set(fact, (size_t)instr->dst);
    if (instr->op == IR_ADDR_OF && instr->a.kind == OPND_VAR)
        bitset_set(fact, (size_t)instr->a.var);
}

static DataflowProblem make_problem(const IrFunction *fn, DataflowMeet meet, const char *name)
{
    DataflowProblem problem = {0};
    problem.name = name;
    problem.direction = DF_FORWARD;
    problem.meet = meet;
    problem.fact_bits = fn->vars.len;
    problem.boundary = init_boundary;
    problem.transfer = init_transfer;
    problem.ctx = fn;
    return problem;
}

typedef struct FirstUse {
    const IrInstr *instr;
    bool maybe;
} FirstUse;

static bool loc_before(SrcLoc a, SrcLoc b)
{
    return a.line < b.line || (a.line == b.line && a.col < b.col);
}

static void remember_use(FirstUse *first, const IrInstr *instr, bool maybe)
{
    if (first->instr == NULL || loc_before(instr->loc, first->instr->loc)) {
        first->instr = instr;
        first->maybe = maybe;
    }
}

static void report(AnalysisContext *ctx, int var_id, const FirstUse *use)
{
    const IrVar *var = ir_var(ctx->fn, var_id);
    Diagnostic *diag = use->maybe
        ? check_report(ctx, CHECK_MAYBE_UNINITIALIZED, use->instr->loc,
                       "'%s' may be used uninitialized", var->name)
        : check_report(ctx, CHECK_UNINITIALIZED, use->instr->loc,
                       "'%s' is used uninitialized", var->name);
    check_note(ctx, diag, var->loc, "'%s' was declared here", var->name);
}

void pass_uninitialized(AnalysisContext *ctx)
{
    const IrFunction *fn = ctx->fn;
    size_t nvars = fn->vars.len;
    if (nvars == 0)
        return;

    DataflowProblem must = make_problem(fn, DF_INTERSECTION, "must-init");
    DataflowProblem may = make_problem(fn, DF_UNION, "may-init");
    DataflowResult must_result = dataflow_solve(fn, &must, ctx->arena);
    DataflowResult may_result = dataflow_solve(fn, &may, ctx->arena);

    FirstUse *first = ARENA_NEW_ARRAY(ctx->arena, FirstUse, nvars);
    Bitset must_fact = bitset_new(ctx->arena, nvars);
    Bitset may_fact = bitset_new(ctx->arena, nvars);

    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        if (!ctx->reachable[block->id])
            continue;

        bitset_copy(&must_fact, &must_result.in[block->id]);
        bitset_copy(&may_fact, &may_result.in[block->id]);
        for (size_t i = 0; i < block->instrs.len; i++) {
            const IrInstr *instr = block->instrs.items[i];
            if (instr->op != IR_EVAL) {
                for (size_t u = 0; u < instr->use_count; u++) {
                    size_t var = (size_t)instr->uses[u];
                    if (!bitset_test(&must_fact, var))
                        remember_use(&first[var], instr, bitset_test(&may_fact, var));
                }
            }
            init_transfer(&must, instr, &must_fact);
            init_transfer(&may, instr, &may_fact);
        }
    }

    for (size_t v = 0; v < nvars; v++) {
        if (first[v].instr == NULL)
            continue;
        if (first[v].maybe && type_is_aggregate(ir_var(fn, (int)v)->type))
            continue;
        report(ctx, (int)v, &first[v]);
    }
}
