#include "ir/cfg.h"

static void add_unique(Arena *arena, BlockVec *list, BasicBlock *block)
{
    for (size_t i = 0; i < list->len; i++)
        if (list->items[i] == block)
            return;
    vec_push(arena, list, block);
}

static void add_edge(Arena *arena, BasicBlock *from, BasicBlock *to)
{
    add_unique(arena, &from->succs, to);
    add_unique(arena, &to->preds, from);
}

void cfg_build_edges(IrFunction *fn, Arena *arena)
{
    for (size_t i = 0; i < fn->blocks.len; i++) {
        vec_clear(&fn->blocks.items[i]->succs);
        vec_clear(&fn->blocks.items[i]->preds);
    }

    for (size_t i = 0; i < fn->blocks.len; i++) {
        BasicBlock *block = fn->blocks.items[i];
        IrInstr *term = ir_terminator(block);
        if (term == NULL)
            continue;
        switch (term->op) {
        case IR_JUMP:
            add_edge(arena, block, term->targets[0]);
            break;
        case IR_BRANCH:
            add_edge(arena, block, term->targets[0]);
            add_edge(arena, block, term->targets[1]);
            break;
        case IR_SWITCH:
            for (size_t c = 0; c < term->cases.len; c++)
                add_edge(arena, block, term->cases.items[c].target);
            add_edge(arena, block, term->default_target);
            break;
        case IR_RETURN:
            add_edge(arena, block, fn->exit);
            break;
        default:
            break;
        }
    }
}

static bool has_user_code(const BasicBlock *block)
{
    for (size_t i = 0; i < block->instrs.len; i++)
        if (!(block->instrs.items[i]->flags & IR_FLAG_SYNTHETIC))
            return true;
    return false;
}

static bool is_trivial_jump(const IrFunction *fn, const BasicBlock *block)
{
    if (block == fn->entry || block == fn->exit || block->suppress_unreachable)
        return false;
    if (block->instrs.len != 1)
        return false;
    const IrInstr *only = block->instrs.items[0];
    return only->op == IR_JUMP && (only->flags & IR_FLAG_SYNTHETIC) && only->targets[0] != block;
}

static BasicBlock *final_target(const IrFunction *fn, BasicBlock *block)
{
    BasicBlock *current = block;
    for (size_t steps = 0; steps <= fn->blocks.len && is_trivial_jump(fn, current); steps++)
        current = current->instrs.items[0]->targets[0];
    return is_trivial_jump(fn, current) ? block : current;
}

static void thread_jumps(IrFunction *fn)
{
    for (size_t i = 0; i < fn->blocks.len; i++) {
        IrInstr *term = ir_terminator(fn->blocks.items[i]);
        if (term == NULL)
            continue;
        switch (term->op) {
        case IR_JUMP:
            term->targets[0] = final_target(fn, term->targets[0]);
            break;
        case IR_BRANCH:
            term->targets[0] = final_target(fn, term->targets[0]);
            term->targets[1] = final_target(fn, term->targets[1]);
            break;
        case IR_SWITCH:
            for (size_t c = 0; c < term->cases.len; c++)
                term->cases.items[c].target = final_target(fn, term->cases.items[c].target);
            term->default_target = final_target(fn, term->default_target);
            break;
        default:
            break;
        }
    }
}

static void remove_dead_blocks(IrFunction *fn, Arena *arena)
{
    size_t n = fn->blocks.len;
    bool *keep = ARENA_NEW_ARRAY(arena, bool, n);
    BasicBlock **stack = ARENA_NEW_ARRAY(arena, BasicBlock *, n);
    size_t top = 0;

    for (size_t i = 0; i < n; i++) {
        BasicBlock *block = fn->blocks.items[i];
        if (block == fn->entry || block == fn->exit || has_user_code(block)) {
            keep[i] = true;
            stack[top++] = block;
        }
    }
    while (top > 0) {
        BasicBlock *block = stack[--top];
        for (size_t i = 0; i < block->succs.len; i++) {
            BasicBlock *succ = block->succs.items[i];
            if (!keep[succ->id]) {
                keep[succ->id] = true;
                stack[top++] = succ;
            }
        }
    }

    BlockVec kept = {0};
    for (size_t i = 0; i < n; i++)
        if (keep[i])
            vec_push(arena, &kept, fn->blocks.items[i]);
    fn->blocks = kept;
}

void cfg_simplify(IrFunction *fn, Arena *arena)
{
    thread_jumps(fn);
    cfg_build_edges(fn, arena);
    remove_dead_blocks(fn, arena);
    for (size_t i = 0; i < fn->blocks.len; i++)
        fn->blocks.items[i]->id = (int)i;
    cfg_build_edges(fn, arena);
}

bool *cfg_reachable_blocks(const IrFunction *fn, Arena *arena)
{
    bool *reachable = ARENA_NEW_ARRAY(arena, bool, fn->blocks.len);
    BasicBlock **stack = ARENA_NEW_ARRAY(arena, BasicBlock *, fn->blocks.len);
    size_t top = 0;

    reachable[fn->entry->id] = true;
    stack[top++] = fn->entry;
    while (top > 0) {
        BasicBlock *block = stack[--top];
        for (size_t i = 0; i < block->succs.len; i++) {
            BasicBlock *succ = block->succs.items[i];
            if (!reachable[succ->id]) {
                reachable[succ->id] = true;
                stack[top++] = succ;
            }
        }
    }
    return reachable;
}

BlockVec cfg_reverse_postorder(const IrFunction *fn, Arena *arena)
{
    size_t n = fn->blocks.len;
    bool *visited = ARENA_NEW_ARRAY(arena, bool, n);
    BasicBlock **postorder = ARENA_NEW_ARRAY(arena, BasicBlock *, n);
    size_t post_len = 0;

    BasicBlock **stack = ARENA_NEW_ARRAY(arena, BasicBlock *, n);
    size_t *next_succ = ARENA_NEW_ARRAY(arena, size_t, n);
    size_t top = 0;

    visited[fn->entry->id] = true;
    stack[top] = fn->entry;
    next_succ[top] = 0;
    top++;
    while (top > 0) {
        BasicBlock *block = stack[top - 1];
        if (next_succ[top - 1] < block->succs.len) {
            BasicBlock *succ = block->succs.items[next_succ[top - 1]++];
            if (!visited[succ->id]) {
                visited[succ->id] = true;
                stack[top] = succ;
                next_succ[top] = 0;
                top++;
            }
        } else {
            postorder[post_len++] = block;
            top--;
        }
    }

    BlockVec order = {0};
    for (size_t i = post_len; i-- > 0;)
        vec_push(arena, &order, postorder[i]);
    for (size_t i = 0; i < n; i++)
        if (!visited[fn->blocks.items[i]->id])
            vec_push(arena, &order, fn->blocks.items[i]);
    return order;
}
