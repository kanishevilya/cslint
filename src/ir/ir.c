#include "ir/ir.h"

#include <string.h>

Operand opnd_none(void)
{
    Operand op = {0};
    op.kind = OPND_NONE;
    op.var = -1;
    return op;
}

Operand opnd_var(int var)
{
    Operand op = opnd_none();
    op.kind = OPND_VAR;
    op.var = var;
    return op;
}

Operand opnd_int(long long value)
{
    Operand op = opnd_none();
    op.kind = OPND_INT;
    op.int_value = value;
    return op;
}

Operand opnd_symbolic_int(long long value, const char *text)
{
    Operand op = opnd_int(value);
    op.text = text;
    return op;
}

Operand opnd_float(double value)
{
    Operand op = opnd_none();
    op.kind = OPND_FLOAT;
    op.float_value = value;
    return op;
}

Operand opnd_string(const char *text)
{
    Operand op = opnd_none();
    op.kind = OPND_STRING;
    op.text = text;
    return op;
}

bool opnd_is_var(Operand op)
{
    return op.kind == OPND_VAR;
}

IrFunction *ir_function_new(Arena *arena, const FuncDef *def, const SourceFile *file)
{
    IrFunction *fn = ARENA_NEW(arena, IrFunction);
    fn->name = def->name;
    fn->def = def;
    fn->file = file;
    fn->return_type = def->type->base;
    return fn;
}

static const char *unique_display_name(const IrFunction *fn, Arena *arena, const char *name)
{
    int same = 0;
    for (size_t i = 0; i < fn->vars.len; i++)
        if (strcmp(fn->vars.items[i].name, name) == 0)
            same++;
    return same == 0 ? name : arena_sprintf(arena, "%s.%d", name, same + 1);
}

int ir_add_var(IrFunction *fn, Arena *arena, const char *name, Type *type, SrcLoc loc,
               unsigned flags)
{
    IrVar var;
    var.name = name;
    var.display = unique_display_name(fn, arena, name);
    var.type = type;
    var.loc = loc;
    var.flags = flags;
    vec_push(arena, &fn->vars, var);
    return (int)fn->vars.len - 1;
}

int ir_new_temp(IrFunction *fn, Arena *arena, Type *type)
{
    const char *name = arena_sprintf(arena, "t%d", ++fn->temp_counter);
    return ir_add_var(fn, arena, name, type, SRCLOC_NONE, VAR_TEMP);
}

BasicBlock *ir_new_block(IrFunction *fn, Arena *arena, const char *label)
{
    BasicBlock *block = ARENA_NEW(arena, BasicBlock);
    block->id = (int)fn->blocks.len;
    block->label = label;
    vec_push(arena, &fn->blocks, block);
    return block;
}

IrInstr *ir_append(Arena *arena, BasicBlock *block, IrOp op, SrcLoc loc)
{
    IrInstr *instr = ARENA_NEW(arena, IrInstr);
    instr->op = op;
    instr->dst = -1;
    instr->a = opnd_none();
    instr->b = opnd_none();
    instr->loc = loc;
    instr->null_test.var = -1;
    vec_push(arena, &block->instrs, instr);
    return instr;
}

typedef VEC(int) IntVec;

static void add_use(Arena *arena, IntVec *uses, Operand op)
{
    if (op.kind != OPND_VAR)
        return;
    for (size_t i = 0; i < uses->len; i++)
        if (uses->items[i] == op.var)
            return;
    vec_push(arena, uses, op.var);
}

static void collect_uses(Arena *arena, const IrInstr *instr, IntVec *uses)
{
    switch (instr->op) {
    case IR_ADDR_OF:
    case IR_DECL:
    case IR_JUMP:
    case IR_UNREACHABLE:
        break;
    case IR_AGG_STORE:
    case IR_AGG_INIT:
    case IR_CALL:
    case IR_COPY:
    case IR_UNARY:
    case IR_BINARY:
    case IR_LOAD:
    case IR_STORE:
    case IR_PTR_ADD:
    case IR_AGG_LOAD:
    case IR_EVAL:
    case IR_BRANCH:
    case IR_SWITCH:
    case IR_RETURN:
        add_use(arena, uses, instr->a);
        add_use(arena, uses, instr->b);
        for (size_t i = 0; i < instr->args.len; i++)
            add_use(arena, uses, instr->args.items[i]);
        break;
    }
}

void ir_compute_uses(IrFunction *fn, Arena *arena)
{
    for (size_t b = 0; b < fn->blocks.len; b++) {
        BasicBlock *block = fn->blocks.items[b];
        for (size_t i = 0; i < block->instrs.len; i++) {
            IrInstr *instr = block->instrs.items[i];
            IntVec uses = {0};
            collect_uses(arena, instr, &uses);
            instr->uses = uses.items;
            instr->use_count = uses.len;
        }
    }
}

bool ir_is_terminator(IrOp op)
{
    return op == IR_JUMP || op == IR_BRANCH || op == IR_SWITCH || op == IR_RETURN ||
           op == IR_UNREACHABLE;
}

IrInstr *ir_terminator(const BasicBlock *block)
{
    if (block->instrs.len == 0)
        return NULL;
    IrInstr *last = vec_last(&block->instrs);
    return ir_is_terminator(last->op) ? last : NULL;
}

bool ir_defines_fully(const IrInstr *instr)
{
    return instr->dst >= 0 && instr->op != IR_AGG_STORE && instr->op != IR_DECL;
}
