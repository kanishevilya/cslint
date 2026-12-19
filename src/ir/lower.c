#include "ir/lower.h"

#include <stdint.h>
#include <string.h>

#include "frontend/const_eval.h"
#include "ir/cfg.h"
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

static void push_scope(Lowerer *lw)
{
    Scope *scope = ARENA_NEW(lw->arena, Scope);
    strmap_init(&scope->names, lw->arena);
    scope->parent = lw->scope;
    lw->scope = scope;
}

static void pop_scope(Lowerer *lw)
{
    lw->scope = lw->scope->parent;
}

static void bind_name(Lowerer *lw, const char *name, int var)
{
    strmap_put(&lw->scope->names, name, (void *)(intptr_t)(var + 1));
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

bool lw_find_local(const Lowerer *lw, const char *name, int *var_out)
{
    for (const Scope *scope = lw->scope; scope != NULL; scope = scope->parent) {
        void *slot = NULL;
        if (strmap_find(&scope->names, name, &slot)) {
            *var_out = (int)(intptr_t)slot - 1;
            return true;
        }
    }
    return false;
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

static void lower_stmt(Lowerer *lw, const Stmt *stmt);

static void finish_into(Lowerer *lw, BasicBlock *target)
{
    if (ir_terminator(lw->cur) == NULL)
        lw_jump(lw, target, SRCLOC_NONE, IR_FLAG_SYNTHETIC);
}

static void start_dead_block(Lowerer *lw, const char *label)
{
    lw->cur = lw_new_block(lw, label);
}

static void push_frame(Lowerer *lw, JumpFrame *frame, JumpFrameKind kind,
                       BasicBlock *break_target, BasicBlock *continue_target)
{
    frame->kind = kind;
    frame->break_target = break_target;
    frame->continue_target = continue_target;
    frame->has_exit = false;
    frame->parent = lw->frames;
    lw->frames = frame;
}

static void pop_frame(Lowerer *lw)
{
    lw->frames = lw->frames->parent;
}

static void lower_decl(Lowerer *lw, const Stmt *stmt)
{
    for (size_t i = 0; i < stmt->decls.len; i++) {
        const VarDecl *decl = stmt->decls.items[i];
        if (decl->type->kind == TY_FUNC)
            continue;
        if (decl->storage == STORAGE_EXTERN) {
            bind_name(lw, decl->name, global_var(lw, decl->name));
            continue;
        }

        bool is_static = decl->storage == STORAGE_STATIC;
        int var = ir_add_var(lw->fn, lw->arena, decl->name, decl->type, decl->loc,
                             is_static ? VAR_STATIC : 0);
        bind_name(lw, decl->name, var);
        if (is_static)
            continue;

        IrInstr *instr = lw_emit(lw, IR_DECL, decl->loc);
        instr->dst = var;
        instr->flags |= IR_FLAG_SYNTHETIC;
        if (decl->init != NULL)
            lower_var_init(lw, var, decl->init, decl->loc);
    }
}

static bool constant_condition(Lowerer *lw, const Expr *cond, bool *value)
{
    long long v;
    if (!const_eval_int(cond, &lw->unit->symbols, &v))
        return false;
    *value = v != 0;
    return true;
}

static size_t record_const_cond(Lowerer *lw, ConstCondKind kind, SrcLoc loc, bool value)
{
    ConstCond fact = {kind, loc, value, false};
    vec_push(lw->arena, &lw->fn->const_conds, fact);
    return lw->fn->const_conds.len - 1;
}

#define NO_FACT ((size_t)-1)

static void set_loop_exit(Lowerer *lw, size_t fact, bool has_exit)
{
    if (fact != NO_FACT)
        lw->fn->const_conds.items[fact].loop_has_exit = has_exit;
}

static void lower_if(Lowerer *lw, const Stmt *stmt)
{
    BasicBlock *then_block = lw_new_block(lw, "if.then");
    BasicBlock *else_block = stmt->if_.else_stmt ? lw_new_block(lw, "if.else") : NULL;
    BasicBlock *end = lw_new_block(lw, "if.end");

    bool value;
    if (constant_condition(lw, stmt->if_.cond, &value)) {
        record_const_cond(lw, CONST_COND_IF, stmt->if_.cond->loc, value);
        if (!value)
            then_block->suppress_unreachable = true;
        else if (else_block != NULL)
            else_block->suppress_unreachable = true;
    }

    lower_cond(lw, stmt->if_.cond, then_block, else_block ? else_block : end);

    lw->cur = then_block;
    lower_stmt(lw, stmt->if_.then_stmt);
    finish_into(lw, end);

    if (else_block != NULL) {
        lw->cur = else_block;
        lower_stmt(lw, stmt->if_.else_stmt);
        finish_into(lw, end);
    }
    lw->cur = end;
}

static void lower_while(Lowerer *lw, const Stmt *stmt)
{
    BasicBlock *cond_block = lw_new_block(lw, "while.cond");
    BasicBlock *body = lw_new_block(lw, "while.body");
    BasicBlock *end = lw_new_block(lw, "while.end");

    size_t fact = NO_FACT;
    bool value;
    if (constant_condition(lw, stmt->while_.cond, &value)) {
        fact = record_const_cond(lw, CONST_COND_LOOP, stmt->while_.cond->loc, value);
        body->suppress_unreachable = !value;
    }

    lw_continue_in(lw, cond_block);
    lower_cond(lw, stmt->while_.cond, body, end);

    JumpFrame frame;
    push_frame(lw, &frame, FRAME_LOOP, end, cond_block);
    lw->cur = body;
    lower_stmt(lw, stmt->while_.body);
    finish_into(lw, cond_block);
    pop_frame(lw);
    set_loop_exit(lw, fact, frame.has_exit);

    lw->cur = end;
}

static void lower_do_while(Lowerer *lw, const Stmt *stmt)
{
    BasicBlock *body = lw_new_block(lw, "do.body");
    BasicBlock *cond_block = lw_new_block(lw, "do.cond");
    BasicBlock *end = lw_new_block(lw, "do.end");

    size_t fact = NO_FACT;
    bool value;
    if (constant_condition(lw, stmt->while_.cond, &value))
        fact = record_const_cond(lw, CONST_COND_DO_WHILE, stmt->while_.cond->loc, value);

    lw_continue_in(lw, body);
    JumpFrame frame;
    push_frame(lw, &frame, FRAME_LOOP, end, cond_block);
    lower_stmt(lw, stmt->while_.body);
    finish_into(lw, cond_block);
    pop_frame(lw);
    set_loop_exit(lw, fact, frame.has_exit);

    lw->cur = cond_block;
    lower_cond(lw, stmt->while_.cond, body, end);
    lw->cur = end;
}

static void lower_for(Lowerer *lw, const Stmt *stmt)
{
    push_scope(lw);
    if (stmt->for_.init != NULL)
        lower_stmt(lw, stmt->for_.init);

    BasicBlock *cond_block = lw_new_block(lw, "for.cond");
    BasicBlock *body = lw_new_block(lw, "for.body");
    BasicBlock *step = lw_new_block(lw, "for.step");
    BasicBlock *end = lw_new_block(lw, "for.end");

    size_t fact = NO_FACT;
    bool value;
    if (stmt->for_.cond == NULL) {
        fact = record_const_cond(lw, CONST_COND_LOOP, stmt->loc, true);
    } else if (constant_condition(lw, stmt->for_.cond, &value)) {
        fact = record_const_cond(lw, CONST_COND_LOOP, stmt->for_.cond->loc, value);
        body->suppress_unreachable = !value;
    }

    lw_continue_in(lw, cond_block);
    if (stmt->for_.cond != NULL)
        lower_cond(lw, stmt->for_.cond, body, end);
    else
        lw_jump(lw, body, stmt->loc, IR_FLAG_SYNTHETIC);

    JumpFrame frame;
    push_frame(lw, &frame, FRAME_LOOP, end, step);
    lw->cur = body;
    lower_stmt(lw, stmt->for_.body);
    finish_into(lw, step);
    pop_frame(lw);
    set_loop_exit(lw, fact, frame.has_exit);

    lw->cur = step;
    if (stmt->for_.step != NULL)
        lower_effect(lw, stmt->for_.step);
    lw_jump(lw, cond_block, stmt->loc, IR_FLAG_SYNTHETIC);

    lw->cur = end;
    pop_scope(lw);
}

static void lower_break(Lowerer *lw, const Stmt *stmt)
{
    JumpFrame *frame = lw->frames;
    if (frame == NULL)
        return;
    frame->has_exit = true;
    lw_jump(lw, frame->break_target, stmt->loc, 0);
    start_dead_block(lw, "after.break");
}

static void lower_continue(Lowerer *lw, const Stmt *stmt)
{
    JumpFrame *frame = lw->frames;
    while (frame != NULL && frame->kind != FRAME_LOOP)
        frame = frame->parent;
    if (frame == NULL)
        return;
    lw_jump(lw, frame->continue_target, stmt->loc, 0);
    start_dead_block(lw, "after.continue");
}

static void lower_return(Lowerer *lw, const Stmt *stmt)
{
    Operand value = stmt->return_value ? lower_rvalue(lw, stmt->return_value) : opnd_none();
    IrInstr *ret = lw_emit(lw, IR_RETURN, stmt->loc);
    ret->a = value;
    lw_mark_loops_exit(lw);
    start_dead_block(lw, "after.return");
}

static void lower_switch(Lowerer *lw, const Stmt *stmt)
{
    Operand value = lower_rvalue(lw, stmt->switch_.cond);
    BasicBlock *dispatch = lw->cur;
    BasicBlock *end = lw_new_block(lw, "switch.end");

    SwitchState state = {0};
    state.parent = lw->switch_state;
    lw->switch_state = &state;
    JumpFrame frame;
    push_frame(lw, &frame, FRAME_SWITCH, end, NULL);

    lw->cur = lw_new_block(lw, "switch.body");
    lower_stmt(lw, stmt->switch_.body);
    finish_into(lw, end);

    pop_frame(lw);
    lw->switch_state = state.parent;

    IrInstr *sw = ir_append(lw->arena, dispatch, IR_SWITCH, stmt->switch_.cond->loc);
    sw->a = value;
    sw->cases = state.cases;
    sw->default_target = state.default_target ? state.default_target : end;
    lw->cur = end;
}

static void lower_case_label(Lowerer *lw, const Stmt *stmt)
{
    bool is_case = stmt->kind == STMT_CASE;
    BasicBlock *block = lw_new_block(lw, is_case ? "switch.case" : "switch.default");
    lw_continue_in(lw, block);

    SwitchState *state = lw->switch_state;
    if (state != NULL) {
        if (is_case) {
            SwitchCase c = {0};
            c.target = block;
            c.value_known = const_eval_int(stmt->case_.value, &lw->unit->symbols, &c.value);
            vec_push(lw->arena, &state->cases, c);
        } else {
            state->default_target = block;
        }
    }
    lower_stmt(lw, stmt->case_.body);
}

static void lower_stmt(Lowerer *lw, const Stmt *stmt)
{
    switch (stmt->kind) {
    case STMT_BLOCK:
        push_scope(lw);
        for (size_t i = 0; i < stmt->block.items.len; i++)
            lower_stmt(lw, stmt->block.items.items[i]);
        pop_scope(lw);
        break;
    case STMT_DECL:
        lower_decl(lw, stmt);
        break;
    case STMT_EXPR:
        lower_effect(lw, stmt->expr);
        break;
    case STMT_IF:
        lower_if(lw, stmt);
        break;
    case STMT_WHILE:
        lower_while(lw, stmt);
        break;
    case STMT_DO_WHILE:
        lower_do_while(lw, stmt);
        break;
    case STMT_FOR:
        lower_for(lw, stmt);
        break;
    case STMT_BREAK:
        lower_break(lw, stmt);
        break;
    case STMT_CONTINUE:
        lower_continue(lw, stmt);
        break;
    case STMT_RETURN:
        lower_return(lw, stmt);
        break;
    case STMT_SWITCH:
        lower_switch(lw, stmt);
        break;
    case STMT_CASE:
    case STMT_DEFAULT:
        lower_case_label(lw, stmt);
        break;
    case STMT_EMPTY:
        break;
    }
}

IrFunction *lower_function(Arena *arena, const TranslationUnit *unit, const FuncDef *def)
{
    Lowerer lw = {0};
    lw.arena = arena;
    lw.unit = unit;
    lw.fn = ir_function_new(arena, def, def->file ? def->file : unit->file);
    strmap_init(&lw.globals, arena);

    push_scope(&lw);
    lw.fn->entry = lw.cur = lw_new_block(&lw, "entry");
    for (size_t i = 0; i < def->type->params.len; i++) {
        const Param *param = &def->type->params.items[i];
        if (param->name == NULL)
            continue;
        int var = ir_add_var(lw.fn, arena, param->name, param->type, param->loc, VAR_PARAM);
        bind_name(&lw, param->name, var);
    }

    lower_stmt(&lw, def->body);

    if (ir_terminator(lw.cur) == NULL) {
        IrInstr *ret = lw_emit(&lw, IR_RETURN, def->end_loc);
        ret->flags |= IR_FLAG_SYNTHETIC | IR_FLAG_IMPLICIT_RETURN;
    }
    lw.fn->exit = lw_new_block(&lw, "exit");
    pop_scope(&lw);

    cfg_build_edges(lw.fn, arena);
    cfg_simplify(lw.fn, arena);
    ir_compute_uses(lw.fn, arena);
    return lw.fn;
}
