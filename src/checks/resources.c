#include "checks/checks.h"
#include "dataflow/dataflow.h"
#include "ir/libc.h"

typedef enum ResState {
    ST_ALLOCATED,
    ST_FREED,
    ST_ESCAPED,
    ST_COUNT,
} ResState;

typedef struct Resource {
    ResourceKind kind;
    const IrInstr *site;
    const char *var_name;
} Resource;

typedef struct ResourceModel {
    const IrFunction *fn;
    Resource *res;
    size_t count;
    size_t nvars;
} ResourceModel;

static size_t pts_bit(const ResourceModel *m, int var, size_t r)
{
    return (size_t)var * m->count + r;
}

static size_t state_bit(const ResourceModel *m, size_t r, ResState s)
{
    return m->nvars * m->count + r * ST_COUNT + (size_t)s;
}

static bool points_to(const ResourceModel *m, const Bitset *fact, int var, size_t r)
{
    return bitset_test(fact, pts_bit(m, var, r));
}

static bool in_state(const ResourceModel *m, const Bitset *fact, size_t r, ResState s)
{
    return bitset_test(fact, state_bit(m, r, s));
}

static void set_state(const ResourceModel *m, Bitset *fact, size_t r, ResState s)
{
    for (int k = 0; k < ST_COUNT; k++)
        bitset_clear(fact, state_bit(m, r, (ResState)k));
    bitset_set(fact, state_bit(m, r, s));
}

static void clear_pts(const ResourceModel *m, Bitset *fact, int var)
{
    for (size_t r = 0; r < m->count; r++)
        bitset_clear(fact, pts_bit(m, var, r));
}

static void copy_pts(const ResourceModel *m, Bitset *fact, int dst, Operand src, bool keep)
{
    if (src.kind == OPND_VAR && src.var == dst)
        return;
    if (!keep)
        clear_pts(m, fact, dst);
    if (src.kind != OPND_VAR)
        return;
    for (size_t r = 0; r < m->count; r++)
        if (points_to(m, fact, src.var, r))
            bitset_set(fact, pts_bit(m, dst, r));
}

static void escape(const ResourceModel *m, Bitset *fact, Operand op)
{
    if (op.kind != OPND_VAR)
        return;
    for (size_t r = 0; r < m->count; r++)
        if (points_to(m, fact, op.var, r))
            set_state(m, fact, r, ST_ESCAPED);
}

static size_t resource_of_site(const ResourceModel *m, const IrInstr *instr)
{
    for (size_t r = 0; r < m->count; r++)
        if (m->res[r].site == instr)
            return r;
    return (size_t)-1;
}

static bool is_global(const ResourceModel *m, int var)
{
    return (ir_var(m->fn, var)->flags & VAR_GLOBAL) != 0;
}

static void release(const ResourceModel *m, Bitset *fact, Operand op)
{
    if (op.kind != OPND_VAR)
        return;
    for (size_t r = 0; r < m->count; r++)
        if (points_to(m, fact, op.var, r))
            set_state(m, fact, r, ST_FREED);
}

static void transfer_call(const ResourceModel *m, const IrInstr *instr, Bitset *fact)
{
    const char *callee = instr->callee;
    Operand first = instr->args.len > 0 ? instr->args.items[0] : opnd_none();

    if (libc_releases(callee) != RES_UNKNOWN || libc_is_realloc(callee)) {
        release(m, fact, first);
    } else if (!libc_borrows_args(callee)) {
        for (size_t i = 0; i < instr->args.len; i++)
            escape(m, fact, instr->args.items[i]);
    }

    if (instr->dst < 0)
        return;
    if (libc_returns_first_arg(callee)) {
        copy_pts(m, fact, instr->dst, first, false);
        return;
    }
    clear_pts(m, fact, instr->dst);
    size_t r = resource_of_site(m, instr);
    if (r != (size_t)-1) {
        bitset_set(fact, pts_bit(m, instr->dst, r));
        set_state(m, fact, r, ST_ALLOCATED);
    }
}

static void res_transfer(const DataflowProblem *problem, const IrInstr *instr, Bitset *fact)
{
    const ResourceModel *m = problem->ctx;
    switch (instr->op) {
    case IR_CALL:
        transfer_call(m, instr, fact);
        break;
    case IR_COPY:
        if (is_global(m, instr->dst))
            escape(m, fact, instr->a);
        copy_pts(m, fact, instr->dst, instr->a, false);
        break;
    case IR_BINARY:
        if (instr->binop == BINOP_ADD || instr->binop == BINOP_SUB) {
            copy_pts(m, fact, instr->dst, instr->a, false);
            copy_pts(m, fact, instr->dst, instr->b, true);
        } else {
            clear_pts(m, fact, instr->dst);
        }
        break;
    case IR_PTR_ADD:
        copy_pts(m, fact, instr->dst, instr->a, false);
        break;
    case IR_ADDR_OF:
        escape(m, fact, instr->a);
        clear_pts(m, fact, instr->dst);
        break;
    case IR_STORE:
    case IR_AGG_STORE:
        escape(m, fact, instr->b);
        break;
    case IR_AGG_INIT:
        for (size_t i = 0; i < instr->args.len; i++)
            escape(m, fact, instr->args.items[i]);
        clear_pts(m, fact, instr->dst);
        break;
    case IR_RETURN:
        escape(m, fact, instr->a);
        break;
    case IR_UNARY:
    case IR_LOAD:
    case IR_AGG_LOAD:
    case IR_DECL:
        clear_pts(m, fact, instr->dst);
        break;
    case IR_EVAL:
    case IR_JUMP:
    case IR_BRANCH:
    case IR_SWITCH:
    case IR_UNREACHABLE:
        break;
    }
}

static void res_edge(const DataflowProblem *problem, const BasicBlock *from, const BasicBlock *to,
                     Bitset *fact)
{
    const ResourceModel *m = problem->ctx;
    const IrInstr *term = ir_terminator(from);
    if (term == NULL || term->op != IR_BRANCH || term->null_test.var < 0)
        return;
    if (term->targets[0] == term->targets[1])
        return;

    bool true_edge = to == term->targets[0];
    bool is_null = true_edge == term->null_test.true_means_null;
    if (!is_null)
        return;

    int var = term->null_test.var;
    size_t count = 0, only = 0;
    for (size_t r = 0; r < m->count; r++) {
        if (points_to(m, fact, var, r)) {
            count++;
            only = r;
        }
    }
    if (count == 1)
        for (int s = 0; s < ST_COUNT; s++)
            bitset_clear(fact, state_bit(m, only, (ResState)s));
    clear_pts(m, fact, var);
}

static void res_boundary(const DataflowProblem *problem, Bitset *fact)
{
    (void)problem;
    bitset_clear_all(fact);
}

static void report_leaks_at(AnalysisContext *ctx, const ResourceModel *m, const IrInstr *ret,
                            const Bitset *fact)
{
    for (size_t r = 0; r < m->count; r++) {
        if (!in_state(m, fact, r, ST_ALLOCATED))
            continue;
        const Resource *res = &m->res[r];
        bool certain = !in_state(m, fact, r, ST_FREED) && !in_state(m, fact, r, ST_ESCAPED);
        bool file = res->kind == RES_FILE;
        const char *what = file ? "file opened" : "memory allocated";
        const char *verb = certain ? (file ? "is not closed" : "is leaked")
                                   : (file ? "may not be closed" : "may be leaked");
        const char *where = (ret->flags & IR_FLAG_IMPLICIT_RETURN) ? "at the end of the function"
                                                                   : "when returning here";
        Diagnostic *diag = res->var_name
            ? check_report(ctx, CHECK_LEAK, ret->loc, "%s into '%s' %s %s", what, res->var_name,
                           verb, where)
            : check_report(ctx, CHECK_LEAK, ret->loc, "%s by '%s' %s %s", what,
                           res->site->callee, verb, where);
        check_note(ctx, diag, res->site->loc, "%s here by '%s'", file ? "opened" : "allocated",
                   res->site->callee);
    }
}

static void report_ignored_allocation(AnalysisContext *ctx, const IrInstr *instr)
{
    check_report(ctx, CHECK_LEAK, instr->loc,
                 "result of '%s' is ignored: the resource is leaked immediately", instr->callee);
}

typedef struct PointerInfo {
    size_t targets;
    size_t freed;
    bool only_freed;
    const Resource *example;
} PointerInfo;

static PointerInfo pointer_info(const ResourceModel *m, const Bitset *fact, Operand op)
{
    PointerInfo info = {0, 0, true, NULL};
    if (op.kind != OPND_VAR)
        return info;
    for (size_t r = 0; r < m->count; r++) {
        if (!points_to(m, fact, op.var, r))
            continue;
        info.targets++;
        if (in_state(m, fact, r, ST_FREED)) {
            info.freed++;
            info.example = &m->res[r];
        }
        if (!in_state(m, fact, r, ST_FREED) || in_state(m, fact, r, ST_ALLOCATED) ||
            in_state(m, fact, r, ST_ESCAPED))
            info.only_freed = false;
    }
    return info;
}

static const char *released_word(ResourceKind kind)
{
    return kind == RES_FILE ? "closed" : "freed";
}

static void check_double_free(AnalysisContext *ctx, const ResourceModel *m, const IrInstr *instr,
                              const Bitset *fact)
{
    Operand arg = instr->args.items[0];
    PointerInfo info = pointer_info(m, fact, arg);
    if (info.freed == 0)
        return;
    const char *name = ir_var(m->fn, arg.var)->name;
    const char *word = released_word(info.example->kind);
    Diagnostic *diag = info.only_freed
        ? check_report(ctx, CHECK_DOUBLE_FREE, instr->loc, "'%s' is %s twice", name, word)
        : check_report(ctx, CHECK_DOUBLE_FREE, instr->loc, "'%s' may be %s twice", name, word);
    check_note(ctx, diag, info.example->site->loc, "%s here by '%s'",
               info.example->kind == RES_FILE ? "opened" : "allocated", info.example->site->callee);
}

static void check_mismatch(AnalysisContext *ctx, const ResourceModel *m, const IrInstr *instr,
                           const Bitset *fact)
{
    Operand arg = instr->args.items[0];
    ResourceKind expected = libc_is_realloc(instr->callee) ? RES_MEMORY : libc_releases(instr->callee);
    if (arg.kind != OPND_VAR)
        return;
    for (size_t r = 0; r < m->count; r++) {
        const Resource *res = &m->res[r];
        if (!points_to(m, fact, arg.var, r) || res->kind == expected ||
            !in_state(m, fact, r, ST_ALLOCATED))
            continue;
        Diagnostic *diag = check_report(ctx, CHECK_MISMATCHED_DEALLOC, instr->loc,
                                        "'%s' was obtained from '%s' and must be released with "
                                        "'%s', not '%s'",
                                        ir_var(m->fn, arg.var)->name, res->site->callee,
                                        libc_release_function(res->kind), instr->callee);
        check_note(ctx, diag, res->site->loc, "obtained here");
    }
}

static void check_use_after_free(AnalysisContext *ctx, const ResourceModel *m,
                                 const IrInstr *instr, Operand op, const Bitset *fact,
                                 Bitset *reported)
{
    PointerInfo info = pointer_info(m, fact, op);
    if (info.freed == 0 || bitset_test(reported, (size_t)op.var))
        return;
    bitset_set(reported, (size_t)op.var);
    const char *name = ir_var(m->fn, op.var)->name;
    const char *word = released_word(info.example->kind);
    Diagnostic *diag = info.only_freed
        ? check_report(ctx, CHECK_USE_AFTER_FREE, instr->loc, "'%s' is used after it was %s",
                       name, word)
        : check_report(ctx, CHECK_USE_AFTER_FREE, instr->loc, "'%s' may be used after it was %s",
                       name, word);
    check_note(ctx, diag, info.example->site->loc, "%s here by '%s'",
               info.example->kind == RES_FILE ? "opened" : "allocated", info.example->site->callee);
}

static void check_instr(AnalysisContext *ctx, const ResourceModel *m, const IrInstr *instr,
                        const Bitset *fact, Bitset *reported)
{
    switch (instr->op) {
    case IR_CALL: {
        bool releases = libc_releases(instr->callee) != RES_UNKNOWN || libc_is_realloc(instr->callee);
        if (releases && instr->args.len > 0) {
            check_double_free(ctx, m, instr, fact);
            check_mismatch(ctx, m, instr, fact);
        }
        for (size_t i = releases ? 1 : 0; i < instr->args.len; i++)
            check_use_after_free(ctx, m, instr, instr->args.items[i], fact, reported);
        if (instr->dst < 0 && libc_allocates(instr->callee) != RES_UNKNOWN)
            report_ignored_allocation(ctx, instr);
        break;
    }
    case IR_LOAD:
    case IR_STORE:
        check_use_after_free(ctx, m, instr, instr->a, fact, reported);
        break;
    default:
        break;
    }
}

static void scan_block(AnalysisContext *ctx, const ResourceModel *m, const DataflowProblem *problem,
                       const DataflowResult *result, const BasicBlock *block, Bitset *reported)
{
    Bitset fact = bitset_clone(ctx->arena, &result->in[block->id]);
    for (size_t i = 0; i < block->instrs.len; i++) {
        const IrInstr *instr = block->instrs.items[i];
        check_instr(ctx, m, instr, &fact, reported);
        problem->transfer(problem, instr, &fact);
        if (instr->op == IR_RETURN)
            report_leaks_at(ctx, m, instr, &fact);
    }
}

static void build_model(const IrFunction *fn, Arena *arena, ResourceModel *m)
{
    typedef VEC(Resource) ResourceVec;
    ResourceVec res = {0};
    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        for (size_t i = 0; i < block->instrs.len; i++) {
            const IrInstr *instr = block->instrs.items[i];
            ResourceKind kind = instr->op == IR_CALL ? libc_allocates(instr->callee) : RES_UNKNOWN;
            if (kind == RES_UNKNOWN)
                continue;
            Resource r = {kind, instr, NULL};
            if (instr->dst >= 0 && !(ir_var(fn, instr->dst)->flags & VAR_TEMP))
                r.var_name = ir_var(fn, instr->dst)->name;
            vec_push(arena, &res, r);
        }
    }
    m->fn = fn;
    m->res = res.items;
    m->count = res.len;
    m->nvars = fn->vars.len;
}

void pass_resources(AnalysisContext *ctx)
{
    const IrFunction *fn = ctx->fn;
    ResourceModel model;
    build_model(fn, ctx->arena, &model);
    if (model.count == 0)
        return;

    DataflowProblem problem = {0};
    problem.name = "resources";
    problem.direction = DF_FORWARD;
    problem.meet = DF_UNION;
    problem.fact_bits = model.nvars * model.count + model.count * ST_COUNT;
    problem.boundary = res_boundary;
    problem.transfer = res_transfer;
    problem.edge = res_edge;
    problem.ctx = &model;

    DataflowResult result = dataflow_solve(fn, &problem, ctx->arena);
    Bitset reported = bitset_new(ctx->arena, model.nvars);
    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        if (ctx->reachable[block->id])
            scan_block(ctx, &model, &problem, &result, block, &reported);
    }
}
