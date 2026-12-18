#include "dataflow/dataflow.h"

#include "ir/cfg.h"

typedef struct Worklist {
    BasicBlock **queue;
    bool *queued;
    size_t head;
    size_t count;
    size_t capacity;
} Worklist;

static void worklist_push(Worklist *wl, BasicBlock *block)
{
    if (wl->queued[block->id])
        return;
    wl->queued[block->id] = true;
    wl->queue[(wl->head + wl->count) % wl->capacity] = block;
    wl->count++;
}

static BasicBlock *worklist_pop(Worklist *wl)
{
    BasicBlock *block = wl->queue[wl->head];
    wl->head = (wl->head + 1) % wl->capacity;
    wl->count--;
    wl->queued[block->id] = false;
    return block;
}

static void meet_into(const DataflowProblem *problem, Bitset *dst, const Bitset *src)
{
    if (problem->meet == DF_UNION)
        bitset_union_with(dst, src);
    else
        bitset_intersect_with(dst, src);
}

static void set_identity(const DataflowProblem *problem, Bitset *fact)
{
    if (problem->meet == DF_UNION)
        bitset_clear_all(fact);
    else
        bitset_set_all(fact);
}

static void transfer_block(const DataflowProblem *problem, const BasicBlock *block, Bitset *fact)
{
    size_t n = block->instrs.len;
    if (problem->direction == DF_FORWARD) {
        for (size_t i = 0; i < n; i++)
            problem->transfer(problem, block->instrs.items[i], fact);
    } else {
        for (size_t i = n; i-- > 0;)
            problem->transfer(problem, block->instrs.items[i], fact);
    }
}

static void compute_entry_fact(const IrFunction *fn, const DataflowProblem *problem,
                               const DataflowResult *r, const BasicBlock *block,
                               Bitset *fact, Bitset *scratch)
{
    bool forward = problem->direction == DF_FORWARD;
    const BlockVec *sources = forward ? &block->preds : &block->succs;
    bool is_boundary = forward ? block == fn->entry : block->succs.len == 0;

    set_identity(problem, fact);
    if (is_boundary) {
        problem->boundary(problem, fact);
        if (!forward)
            return;
    }

    for (size_t i = 0; i < sources->len; i++) {
        const BasicBlock *src = sources->items[i];
        if (forward) {
            bitset_copy(scratch, &r->out[src->id]);
            if (problem->edge != NULL)
                problem->edge(problem, src, block, scratch);
            meet_into(problem, fact, scratch);
        } else {
            meet_into(problem, fact, &r->in[src->id]);
        }
    }
}

DataflowResult dataflow_solve(const IrFunction *fn, const DataflowProblem *problem, Arena *arena)
{
    size_t n = fn->blocks.len;
    bool forward = problem->direction == DF_FORWARD;

    DataflowResult r = {0};
    r.fn = fn;
    r.problem = problem;
    r.in = ARENA_NEW_ARRAY(arena, Bitset, n);
    r.out = ARENA_NEW_ARRAY(arena, Bitset, n);
    for (size_t i = 0; i < n; i++) {
        r.in[i] = bitset_new(arena, problem->fact_bits);
        r.out[i] = bitset_new(arena, problem->fact_bits);
        set_identity(problem, &r.in[i]);
        set_identity(problem, &r.out[i]);
    }

    Worklist wl = {0};
    wl.capacity = n;
    wl.queue = ARENA_NEW_ARRAY(arena, BasicBlock *, n);
    wl.queued = ARENA_NEW_ARRAY(arena, bool, n);

    BlockVec order = cfg_reverse_postorder(fn, arena);
    for (size_t i = 0; i < order.len; i++)
        worklist_push(&wl, order.items[forward ? i : order.len - 1 - i]);

    Bitset updated = bitset_new(arena, problem->fact_bits);
    Bitset scratch = bitset_new(arena, problem->fact_bits);

    while (wl.count > 0) {
        BasicBlock *block = worklist_pop(&wl);
        r.visits++;

        Bitset *entry_side = forward ? &r.in[block->id] : &r.out[block->id];
        Bitset *exit_side = forward ? &r.out[block->id] : &r.in[block->id];

        compute_entry_fact(fn, problem, &r, block, entry_side, &scratch);
        bitset_copy(&updated, entry_side);
        transfer_block(problem, block, &updated);

        if (!bitset_equals(&updated, exit_side)) {
            bitset_copy(exit_side, &updated);
            const BlockVec *dependents = forward ? &block->succs : &block->preds;
            for (size_t i = 0; i < dependents->len; i++)
                worklist_push(&wl, dependents->items[i]);
        }
    }
    return r;
}

void dataflow_visit_block(const DataflowResult *result, const BasicBlock *block,
                          DataflowVisitor visit, void *data, Arena *arena)
{
    const DataflowProblem *problem = result->problem;
    bool forward = problem->direction == DF_FORWARD;
    Bitset fact = bitset_clone(arena, forward ? &result->in[block->id] : &result->out[block->id]);

    size_t n = block->instrs.len;
    for (size_t k = 0; k < n; k++) {
        const IrInstr *instr = block->instrs.items[forward ? k : n - 1 - k];
        visit(instr, &fact, data);
        problem->transfer(problem, instr, &fact);
    }
}
