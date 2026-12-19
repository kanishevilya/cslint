#include "checks/checks.h"

#include <string.h>

typedef struct Region {
    bool suppressed;
    bool has_real_code;
    const IrInstr *first;
} Region;

static bool loc_before(SrcLoc a, SrcLoc b)
{
    return a.line < b.line || (a.line == b.line && a.col < b.col);
}

static bool is_stray_jump(const IrInstr *instr)
{
    return instr->op == IR_JUMP;
}

static void add_block_to_region(const BasicBlock *block, Region *region)
{
    region->suppressed |= block->suppress_unreachable;
    for (size_t i = 0; i < block->instrs.len; i++) {
        const IrInstr *instr = block->instrs.items[i];
        if (instr->flags & IR_FLAG_SYNTHETIC)
            continue;
        if (!is_stray_jump(instr))
            region->has_real_code = true;
        if (region->first == NULL || loc_before(instr->loc, region->first->loc))
            region->first = instr;
    }
}

static Region collect_region(AnalysisContext *ctx, BasicBlock *head, bool *covered)
{
    size_t n = ctx->fn->blocks.len;
    BasicBlock **stack = ARENA_NEW_ARRAY(ctx->arena, BasicBlock *, n);
    size_t top = 0;
    Region region = {false, false, NULL};

    covered[head->id] = true;
    stack[top++] = head;
    while (top > 0) {
        BasicBlock *block = stack[--top];
        add_block_to_region(block, &region);
        for (size_t i = 0; i < block->succs.len; i++) {
            BasicBlock *succ = block->succs.items[i];
            if (!ctx->reachable[succ->id] && !covered[succ->id]) {
                covered[succ->id] = true;
                stack[top++] = succ;
            }
        }
    }
    return region;
}

static void report_region(AnalysisContext *ctx, const Region *region)
{
    if (region->suppressed || !region->has_real_code || region->first == NULL)
        return;
    check_report(ctx, CHECK_UNREACHABLE_CODE, region->first->loc, "code will never be executed");
}

static void check_unreachable_code(AnalysisContext *ctx)
{
    const IrFunction *fn = ctx->fn;
    bool *covered = ARENA_NEW_ARRAY(ctx->arena, bool, fn->blocks.len);

    for (size_t i = 0; i < fn->blocks.len; i++) {
        BasicBlock *block = fn->blocks.items[i];
        if (ctx->reachable[block->id] || covered[block->id] || block == fn->exit)
            continue;
        if (block->preds.len == 0) {
            Region region = collect_region(ctx, block, covered);
            report_region(ctx, &region);
        }
    }
    for (size_t i = 0; i < fn->blocks.len; i++) {
        BasicBlock *block = fn->blocks.items[i];
        if (ctx->reachable[block->id] || covered[block->id] || block == fn->exit)
            continue;
        Region region = collect_region(ctx, block, covered);
        report_region(ctx, &region);
    }
}

static void check_missing_return(AnalysisContext *ctx)
{
    const IrFunction *fn = ctx->fn;
    if (fn->return_type == NULL || type_is_void(fn->return_type) || strcmp(fn->name, "main") == 0)
        return;

    for (size_t i = 0; i < fn->blocks.len; i++) {
        const BasicBlock *block = fn->blocks.items[i];
        const IrInstr *term = ir_terminator(block);
        if (!ctx->reachable[block->id] || term == NULL || term->op != IR_RETURN)
            continue;
        if (term->flags & IR_FLAG_IMPLICIT_RETURN) {
            check_report(ctx, CHECK_RETURN_TYPE, term->loc,
                         "control reaches end of non-void function '%s'", fn->name);
        } else if (term->a.kind == OPND_NONE) {
            check_report(ctx, CHECK_RETURN_TYPE, term->loc,
                         "'return' with no value in function '%s' returning non-void", fn->name);
        }
    }
}

void pass_reachability(AnalysisContext *ctx)
{
    check_unreachable_code(ctx);
    check_missing_return(ctx);
}
