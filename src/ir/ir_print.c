#include "ir/ir.h"

const char *ir_op_name(IrOp op)
{
    switch (op) {
    case IR_COPY:        return "copy";
    case IR_UNARY:       return "unary";
    case IR_BINARY:      return "binary";
    case IR_CALL:        return "call";
    case IR_ADDR_OF:     return "addr";
    case IR_LOAD:        return "load";
    case IR_STORE:       return "store";
    case IR_PTR_ADD:     return "ptradd";
    case IR_AGG_LOAD:    return "aggload";
    case IR_AGG_STORE:   return "aggstore";
    case IR_AGG_INIT:    return "agginit";
    case IR_DECL:        return "decl";
    case IR_EVAL:        return "eval";
    case IR_JUMP:        return "jump";
    case IR_BRANCH:      return "branch";
    case IR_SWITCH:      return "switch";
    case IR_RETURN:      return "return";
    case IR_UNREACHABLE: return "unreachable";
    }
    return "?";
}

void ir_print_operand(FILE *out, const IrFunction *fn, Operand op)
{
    switch (op.kind) {
    case OPND_NONE:
        fputs("<none>", out);
        break;
    case OPND_VAR:
        fputs(ir_var(fn, op.var)->display, out);
        break;
    case OPND_INT:
        if (op.text != NULL)
            fputs(op.text, out);
        else
            fprintf(out, "%lld", op.int_value);
        break;
    case OPND_FLOAT:
        fprintf(out, "%g", op.float_value);
        break;
    case OPND_STRING:
        fputs(op.text, out);
        break;
    }
}

static void print_operand_list(FILE *out, const IrFunction *fn, const OperandVec *ops)
{
    for (size_t i = 0; i < ops->len; i++) {
        if (i > 0)
            fputs(", ", out);
        ir_print_operand(out, fn, ops->items[i]);
    }
}

static void print_dst(FILE *out, const IrFunction *fn, const IrInstr *instr)
{
    if (instr->dst >= 0)
        fprintf(out, "%s = ", ir_var(fn, instr->dst)->display);
}

void ir_print_instr(FILE *out, const IrFunction *fn, const IrInstr *instr)
{
    const char *path = instr->path ? instr->path : "";

    switch (instr->op) {
    case IR_COPY:
        print_dst(out, fn, instr);
        ir_print_operand(out, fn, instr->a);
        break;
    case IR_UNARY:
        print_dst(out, fn, instr);
        fputs(unary_op_name(instr->unop), out);
        ir_print_operand(out, fn, instr->a);
        break;
    case IR_BINARY:
        print_dst(out, fn, instr);
        ir_print_operand(out, fn, instr->a);
        fprintf(out, " %s ", binary_op_name(instr->binop));
        ir_print_operand(out, fn, instr->b);
        break;
    case IR_CALL:
        print_dst(out, fn, instr);
        fputs("call ", out);
        if (instr->callee != NULL)
            fputs(instr->callee, out);
        else
            ir_print_operand(out, fn, instr->a);
        fputc('(', out);
        print_operand_list(out, fn, &instr->args);
        fputc(')', out);
        break;
    case IR_ADDR_OF:
        print_dst(out, fn, instr);
        fputc('&', out);
        ir_print_operand(out, fn, instr->a);
        fputs(path, out);
        break;
    case IR_LOAD:
        print_dst(out, fn, instr);
        fputs(path[0] ? "load " : "load *", out);
        ir_print_operand(out, fn, instr->a);
        fputs(path, out);
        break;
    case IR_STORE:
        fputs(path[0] ? "store " : "store *", out);
        ir_print_operand(out, fn, instr->a);
        fprintf(out, "%s = ", path);
        ir_print_operand(out, fn, instr->b);
        break;
    case IR_PTR_ADD:
        print_dst(out, fn, instr);
        fputs("&", out);
        ir_print_operand(out, fn, instr->a);
        fputs(path, out);
        break;
    case IR_AGG_LOAD:
        print_dst(out, fn, instr);
        ir_print_operand(out, fn, instr->a);
        fputs(path, out);
        break;
    case IR_AGG_STORE:
        fprintf(out, "%s%s = ", ir_var(fn, instr->dst)->display, path);
        ir_print_operand(out, fn, instr->b);
        break;
    case IR_AGG_INIT:
        print_dst(out, fn, instr);
        fputc('{', out);
        print_operand_list(out, fn, &instr->args);
        fputc('}', out);
        break;
    case IR_DECL:
        fprintf(out, "decl %s", ir_var(fn, instr->dst)->display);
        break;
    case IR_EVAL:
        fputs("eval ", out);
        ir_print_operand(out, fn, instr->a);
        break;
    case IR_JUMP:
        fprintf(out, "jump bb%d", instr->targets[0]->id);
        break;
    case IR_BRANCH:
        fputs("branch ", out);
        ir_print_operand(out, fn, instr->a);
        fprintf(out, " ? bb%d : bb%d", instr->targets[0]->id, instr->targets[1]->id);
        if (instr->null_test.var >= 0)
            fprintf(out, "    ; true means %s %s NULL", ir_var(fn, instr->null_test.var)->display,
                    instr->null_test.true_means_null ? "==" : "!=");
        break;
    case IR_SWITCH:
        fputs("switch ", out);
        ir_print_operand(out, fn, instr->a);
        fputs(" [", out);
        for (size_t i = 0; i < instr->cases.len; i++) {
            const SwitchCase *c = &instr->cases.items[i];
            if (c->value_known)
                fprintf(out, "%lld: bb%d, ", c->value, c->target->id);
            else
                fprintf(out, "?: bb%d, ", c->target->id);
        }
        fprintf(out, "default: bb%d]", instr->default_target->id);
        break;
    case IR_RETURN:
        fputs("return", out);
        if (instr->a.kind != OPND_NONE) {
            fputc(' ', out);
            ir_print_operand(out, fn, instr->a);
        }
        if (instr->flags & IR_FLAG_IMPLICIT_RETURN)
            fputs("    ; end of function", out);
        break;
    case IR_UNREACHABLE:
        fputs("unreachable", out);
        break;
    }
}

static const char *var_kind(const IrVar *var)
{
    if (var->flags & VAR_PARAM)
        return "param";
    if (var->flags & VAR_GLOBAL)
        return "global";
    if (var->flags & VAR_STATIC)
        return "static";
    if (var->flags & VAR_TEMP)
        return "temp";
    return "local";
}

void ir_print_function(FILE *out, const IrFunction *fn)
{
    fprintf(out, "function %s\n", fn->name);
    fputs("  vars:", out);
    for (size_t i = 0; i < fn->vars.len; i++) {
        const IrVar *var = &fn->vars.items[i];
        if (var->flags & VAR_TEMP)
            continue;
        fprintf(out, " %s(%s%s)", var->display, var_kind(var),
                (var->flags & VAR_ADDR_TAKEN) ? ",&" : "");
    }
    fputc('\n', out);
    for (size_t i = 0; i < fn->const_conds.len; i++) {
        const ConstCond *c = &fn->const_conds.items[i];
        fprintf(out, "  constant condition @%d:%d: always %s%s\n", c->loc.line, c->loc.col,
                c->value ? "true" : "false",
                c->kind == CONST_COND_IF ? "" : (c->loop_has_exit ? " (loop has exit)" : " (no exit)"));
    }

    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        fprintf(out, "bb%d [%s]%s", block->id, block->label ? block->label : "",
                block->suppress_unreachable ? " (dead on purpose)" : "");
        if (block->preds.len > 0) {
            fputs("    preds:", out);
            for (size_t i = 0; i < block->preds.len; i++)
                fprintf(out, " bb%d", block->preds.items[i]->id);
        }
        fputc('\n', out);
        for (size_t i = 0; i < block->instrs.len; i++) {
            const IrInstr *instr = block->instrs.items[i];
            if (instr->loc.line > 0)
                fprintf(out, "  %4d:%-4d ", instr->loc.line, instr->loc.col);
            else
                fputs("            ", out);
            ir_print_instr(out, fn, instr);
            fputc('\n', out);
        }
    }
    fputc('\n', out);
}
