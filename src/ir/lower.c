#include "ir/lower.h"

#include <stdint.h>
#include <string.h>

#include "ir/lower_internal.h"

BasicBlock *lw_new_block(Lowerer *lw, const char *label)
{
    return ir_new_block(lw->fn, lw->arena, label);
}

IrInstr *lw_emit(Lowerer *lw, IrOp op, SrcLoc loc)
{
    return ir_append(lw->arena, lw->cur, op, loc);
}

void lw_jump(Lowerer *lw, BasicBlock *target, SrcLoc loc, unsigned flags)
{
    IrInstr *jump = lw_emit(lw, IR_JUMP, loc);
    jump->targets[0] = target;
    jump->flags |= flags;
}

IrInstr *lw_branch(Lowerer *lw, Operand cond, BasicBlock *if_true, BasicBlock *if_false, SrcLoc loc)
{
    IrInstr *branch = lw_emit(lw, IR_BRANCH, loc);
    branch->a = cond;
    branch->targets[0] = if_true;
    branch->targets[1] = if_false;
    return branch;
}

void lw_continue_in(Lowerer *lw, BasicBlock *block)
{
    if (ir_terminator(lw->cur) == NULL)
        lw_jump(lw, block, SRCLOC_NONE, IR_FLAG_SYNTHETIC);
    lw->cur = block;
}

int lw_temp(Lowerer *lw, Type *type)
{
    return ir_new_temp(lw->fn, lw->arena, type);
}

static int global_var(Lowerer *lw, const char *name)
{
    void *slot = NULL;
    if (strmap_find(&lw->globals, name, &slot))
        return (int)(intptr_t)slot - 1;

    const GlobalSymbol *sym = strmap_get(&lw->unit->symbols, name);
    Type *type = sym ? sym->type : type_new(lw->arena, TY_UNKNOWN);
    SrcLoc loc = sym ? sym->loc : SRCLOC_NONE;
    int var = ir_add_var(lw->fn, lw->arena, name, type, loc, VAR_GLOBAL);
    strmap_put(&lw->globals, name, (void *)(intptr_t)(var + 1));
    return var;
}

NameInfo lw_resolve(Lowerer *lw, const char *name)
{
    NameInfo info = {NAME_VAR, -1, 0};

    for (Scope *scope = lw->scope; scope != NULL; scope = scope->parent) {
        void *slot = NULL;
        if (strmap_find(&scope->names, name, &slot)) {
            info.var = (int)(intptr_t)slot - 1;
            return info;
        }
    }

    if (strcmp(name, "NULL") == 0 || strcmp(name, "false") == 0 || strcmp(name, "true") == 0) {
        info.kind = NAME_CONST;
        info.value = strcmp(name, "true") == 0;
        return info;
    }

    const GlobalSymbol *sym = strmap_get(&lw->unit->symbols, name);
    if (sym != NULL && sym->kind == GLOBAL_ENUM_CONST) {
        info.kind = NAME_CONST;
        info.value = sym->value;
        return info;
    }

    info.var = global_var(lw, name);
    return info;
}

void lw_mark_loops_exit(Lowerer *lw)
{
    for (JumpFrame *frame = lw->frames; frame != NULL; frame = frame->parent)
        if (frame->kind == FRAME_LOOP)
            frame->has_exit = true;
}
