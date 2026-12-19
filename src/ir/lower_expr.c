#include "frontend/const_eval.h"
#include "ir/libc.h"
#include "ir/lower_internal.h"

typedef enum PlaceKind {
    PLACE_NONE,
    PLACE_VAR,
    PLACE_AGG,
    PLACE_MEM,
} PlaceKind;

typedef struct Place {
    PlaceKind kind;
    int var;
    Operand ptr;
    OperandVec indices;
    const char *path;
    Type *type;
} Place;

static Operand lower_expr(Lowerer *lw, const Expr *expr, bool want_value);

static Type *unknown_type(Lowerer *lw)
{
    return type_new(lw->arena, TY_UNKNOWN);
}

static Type *element_type(Lowerer *lw, const Type *type)
{
    if ((type_is_pointer(type) || type_is_array(type)) && type->base != NULL)
        return type->base;
    return unknown_type(lw);
}

static bool is_temp(const Lowerer *lw, Operand op)
{
    return op.kind == OPND_VAR && (ir_var(lw->fn, op.var)->flags & VAR_TEMP);
}

static const char *operand_text(Lowerer *lw, Operand op)
{
    switch (op.kind) {
    case OPND_VAR:    return ir_var(lw->fn, op.var)->display;
    case OPND_INT:    return op.text ? op.text : arena_sprintf(lw->arena, "%lld", op.int_value);
    case OPND_FLOAT:  return arena_sprintf(lw->arena, "%g", op.float_value);
    case OPND_STRING: return op.text;
    case OPND_NONE:   return "?";
    }
    return "?";
}

static Operand new_temp(Lowerer *lw, Type *type)
{
    return opnd_var(lw_temp(lw, type));
}

static void store_to_var(Lowerer *lw, int var, Operand value, SrcLoc loc, unsigned flags)
{
    BasicBlock *block = lw->cur;
    if (is_temp(lw, value) && block->instrs.len > 0) {
        IrInstr *last = vec_last(&block->instrs);
        if (last->dst == value.var && ir_defines_fully(last)) {
            last->dst = var;
            last->loc = loc;
            last->flags |= flags;
            return;
        }
    }
    IrInstr *copy = lw_emit(lw, IR_COPY, loc);
    copy->dst = var;
    copy->a = value;
    copy->flags |= flags;
}

static Place place_none(Lowerer *lw)
{
    Place place = {0};
    place.kind = PLACE_NONE;
    place.var = -1;
    place.ptr = opnd_none();
    place.path = "";
    place.type = unknown_type(lw);
    return place;
}

static Place place_mem(Lowerer *lw, Operand ptr, const char *path, Type *type)
{
    Place place = place_none(lw);
    place.kind = PLACE_MEM;
    place.ptr = ptr;
    place.path = path;
    place.type = type;
    return place;
}

static void add_index(Lowerer *lw, Place *place, Operand index, Type *elem)
{
    if (place->kind == PLACE_VAR)
        place->kind = PLACE_AGG;
    vec_push(lw->arena, &place->indices, index);
    place->path = arena_sprintf(lw->arena, "%s[%s]", place->path, operand_text(lw, index));
    place->type = elem;
}

static Place lower_place(Lowerer *lw, const Expr *expr);

static Place place_of_member(Lowerer *lw, const Expr *expr)
{
    Place place = lower_place(lw, expr->member.base);
    if (place.kind == PLACE_NONE) {
        Operand value = lower_expr(lw, expr->member.base, true);
        if (value.kind != OPND_VAR)
            return place_none(lw);
        place.kind = PLACE_VAR;
        place.var = value.var;
        place.type = ir_var(lw->fn, value.var)->type;
    }
    Type *field = type_field(place.type, expr->member.field);
    if (place.kind == PLACE_VAR)
        place.kind = PLACE_AGG;
    place.path = arena_sprintf(lw->arena, "%s.%s", place.path, expr->member.field);
    place.type = field ? field : unknown_type(lw);
    return place;
}

static Place place_of_arrow(Lowerer *lw, const Expr *expr)
{
    Type *pointee = element_type(lw, lw_expr_type(lw, expr->member.base));
    Operand ptr = lower_expr(lw, expr->member.base, true);
    Type *field = type_field(pointee, expr->member.field);
    return place_mem(lw, ptr, arena_sprintf(lw->arena, "->%s", expr->member.field),
                     field ? field : unknown_type(lw));
}

static Place place_of_index(Lowerer *lw, const Expr *expr)
{
    const Expr *base = expr->index.base;
    const Expr *index = expr->index.index;
    Type *base_type = lw_expr_type(lw, base);
    if (!type_is_pointer(base_type) && !type_is_array(base_type)) {
        Type *index_type = lw_expr_type(lw, index);
        if (type_is_pointer(index_type) || type_is_array(index_type)) {
            const Expr *swap = base;
            base = index;
            index = swap;
            base_type = index_type;
        }
    }
    Type *elem = element_type(lw, base_type);

    if (type_is_array(base_type)) {
        Place place = lower_place(lw, base);
        if (place.kind != PLACE_NONE) {
            add_index(lw, &place, lower_expr(lw, index, true), elem);
            return place;
        }
    }
    Operand ptr = lower_expr(lw, base, true);
    Place place = place_mem(lw, ptr, "", elem);
    add_index(lw, &place, lower_expr(lw, index, true), elem);
    return place;
}

static Place place_of_deref(Lowerer *lw, const Expr *expr)
{
    const Expr *operand = expr->unary.operand;
    Type *type = lw_expr_type(lw, operand);
    Type *elem = element_type(lw, type);
    if (type_is_array(type)) {
        Place place = lower_place(lw, operand);
        if (place.kind != PLACE_NONE) {
            add_index(lw, &place, opnd_int(0), elem);
            return place;
        }
    }
    return place_mem(lw, lower_expr(lw, operand, true), "", elem);
}

static Place lower_place(Lowerer *lw, const Expr *expr)
{
    switch (expr->kind) {
    case EXPR_IDENT: {
        NameInfo info = lw_resolve(lw, expr->name);
        if (info.kind != NAME_VAR)
            return place_none(lw);
        Place place = place_none(lw);
        place.kind = PLACE_VAR;
        place.var = info.var;
        place.type = ir_var(lw->fn, info.var)->type;
        if (place.type == NULL)
            place.type = unknown_type(lw);
        return place;
    }
    case EXPR_MEMBER:
        return expr->member.arrow ? place_of_arrow(lw, expr) : place_of_member(lw, expr);
    case EXPR_INDEX:
        return place_of_index(lw, expr);
    case EXPR_UNARY:
        if (expr->unary.op == UNOP_DEREF)
            return place_of_deref(lw, expr);
        return place_none(lw);
    default:
        return place_none(lw);
    }
}

static void mark_address_taken(Lowerer *lw, int var)
{
    ir_var(lw->fn, var)->flags |= VAR_ADDR_TAKEN;
}

static Operand address_of(Lowerer *lw, const Place *place, SrcLoc loc)
{
    if (place->kind == PLACE_NONE)
        return opnd_none();
    if (place->kind == PLACE_MEM && place->indices.len == 0 && place->path[0] == '\0')
        return place->ptr;

    Operand result = new_temp(lw, type_pointer_to(lw->arena, place->type));
    IrInstr *instr = lw_emit(lw, place->kind == PLACE_MEM ? IR_PTR_ADD : IR_ADDR_OF, loc);
    instr->dst = result.var;
    instr->a = place->kind == PLACE_MEM ? place->ptr : opnd_var(place->var);
    instr->args = place->indices;
    instr->path = place->path;
    if (place->kind != PLACE_MEM)
        mark_address_taken(lw, place->var);
    return result;
}

static Operand read_place(Lowerer *lw, const Place *place, SrcLoc loc)
{
    if (type_is_array(place->type))
        return address_of(lw, place, loc);

    switch (place->kind) {
    case PLACE_NONE:
        return opnd_none();
    case PLACE_VAR:
        return opnd_var(place->var);
    case PLACE_AGG:
    case PLACE_MEM: {
        Operand result = new_temp(lw, place->type);
        IrInstr *instr = lw_emit(lw, place->kind == PLACE_AGG ? IR_AGG_LOAD : IR_LOAD, loc);
        instr->dst = result.var;
        instr->a = place->kind == PLACE_AGG ? opnd_var(place->var) : place->ptr;
        instr->args = place->indices;
        instr->path = place->path;
        return result;
    }
    }
    return opnd_none();
}

static void write_place(Lowerer *lw, const Place *place, Operand value, SrcLoc loc, unsigned flags)
{
    IrInstr *instr;
    switch (place->kind) {
    case PLACE_NONE:
        break;
    case PLACE_VAR:
        store_to_var(lw, place->var, value, loc, flags);
        break;
    case PLACE_AGG:
        instr = lw_emit(lw, IR_AGG_STORE, loc);
        instr->dst = place->var;
        instr->b = value;
        instr->args = place->indices;
        instr->path = place->path;
        instr->flags |= flags;
        break;
    case PLACE_MEM:
        instr = lw_emit(lw, IR_STORE, loc);
        instr->a = place->ptr;
        instr->b = value;
        instr->args = place->indices;
        instr->path = place->path;
        instr->flags |= flags;
        break;
    }
}

static Operand lower_unary_value(Lowerer *lw, const Expr *expr)
{
    Operand a = lower_expr(lw, expr->unary.operand, true);
    if (a.kind == OPND_INT && a.text == NULL) {
        switch (expr->unary.op) {
        case UNOP_NEG:    return opnd_int((long long)(0ull - (unsigned long long)a.int_value));
        case UNOP_PLUS:   return a;
        case UNOP_BITNOT: return opnd_int(~a.int_value);
        case UNOP_NOT:    return opnd_int(!a.int_value);
        default:          break;
        }
    }
    Operand result = new_temp(lw, lw_expr_type(lw, expr));
    IrInstr *instr = lw_emit(lw, IR_UNARY, expr->loc);
    instr->dst = result.var;
    instr->unop = expr->unary.op;
    instr->a = a;
    return result;
}

static Operand emit_binary(Lowerer *lw, BinaryOp op, Operand a, Operand b, Type *type, SrcLoc loc)
{
    Operand result = new_temp(lw, type);
    IrInstr *instr = lw_emit(lw, IR_BINARY, loc);
    instr->dst = result.var;
    instr->binop = op;
    instr->a = a;
    instr->b = b;
    return result;
}

static Operand lower_inc_dec(Lowerer *lw, const Expr *expr, bool want_value)
{
    UnaryOp op = expr->unary.op;
    bool is_post = op == UNOP_POST_INC || op == UNOP_POST_DEC;
    BinaryOp arith = (op == UNOP_PRE_INC || op == UNOP_POST_INC) ? BINOP_ADD : BINOP_SUB;

    Place place = lower_place(lw, expr->unary.operand);
    if (place.kind == PLACE_NONE)
        return lower_expr(lw, expr->unary.operand, want_value);

    Operand old = read_place(lw, &place, expr->loc);
    Operand saved = old;
    if (is_post && want_value && place.kind == PLACE_VAR) {
        saved = new_temp(lw, place.type);
        IrInstr *copy = lw_emit(lw, IR_COPY, expr->loc);
        copy->dst = saved.var;
        copy->a = old;
    }
    Operand updated = emit_binary(lw, arith, old, opnd_int(1), place.type, expr->loc);
    write_place(lw, &place, updated, expr->loc, 0);

    if (!want_value)
        return opnd_none();
    if (is_post)
        return saved;
    return place.kind == PLACE_VAR ? opnd_var(place.var) : updated;
}

static Operand lower_assign(Lowerer *lw, const Expr *expr, bool want_value)
{
    Place place = lower_place(lw, expr->assign.target);
    Operand value;
    if (expr->assign.op == BINOP_NONE) {
        value = lower_expr(lw, expr->assign.value, true);
    } else {
        Operand old = read_place(lw, &place, expr->loc);
        Operand rhs = lower_expr(lw, expr->assign.value, true);
        value = emit_binary(lw, expr->assign.op, old, rhs, place.type, expr->loc);
    }
    write_place(lw, &place, value, expr->loc, 0);

    if (!want_value)
        return opnd_none();
    return place.kind == PLACE_VAR ? opnd_var(place.var) : value;
}

static Operand lower_logical_value(Lowerer *lw, const Expr *expr)
{
    Operand result = new_temp(lw, type_new(lw->arena, TY_INT));
    BasicBlock *if_true = lw_new_block(lw, "logic.true");
    BasicBlock *if_false = lw_new_block(lw, "logic.false");
    BasicBlock *join = lw_new_block(lw, "logic.end");

    lower_cond(lw, expr, if_true, if_false);

    lw->cur = if_true;
    store_to_var(lw, result.var, opnd_int(1), expr->loc, 0);
    lw_jump(lw, join, expr->loc, IR_FLAG_SYNTHETIC);

    lw->cur = if_false;
    store_to_var(lw, result.var, opnd_int(0), expr->loc, 0);
    lw_jump(lw, join, expr->loc, IR_FLAG_SYNTHETIC);

    lw->cur = join;
    return result;
}

static Operand lower_ternary(Lowerer *lw, const Expr *expr)
{
    Operand result = new_temp(lw, lw_expr_type(lw, expr));
    BasicBlock *then_block = lw_new_block(lw, "cond.then");
    BasicBlock *else_block = lw_new_block(lw, "cond.else");
    BasicBlock *join = lw_new_block(lw, "cond.end");

    lower_cond(lw, expr->ternary.cond, then_block, else_block);

    lw->cur = then_block;
    store_to_var(lw, result.var, lower_expr(lw, expr->ternary.then_expr, true), expr->loc, 0);
    lw_jump(lw, join, expr->loc, IR_FLAG_SYNTHETIC);

    lw->cur = else_block;
    store_to_var(lw, result.var, lower_expr(lw, expr->ternary.else_expr, true), expr->loc, 0);
    lw_jump(lw, join, expr->loc, IR_FLAG_SYNTHETIC);

    lw->cur = join;
    return result;
}

static Operand lower_call(Lowerer *lw, const Expr *expr, bool want_value)
{
    const Expr *callee = expr->call.callee;
    const char *name = callee->kind == EXPR_IDENT ? callee->name : NULL;
    int local;
    if (name != NULL && lw_find_local(lw, name, &local))
        name = NULL;
    Operand callee_value = name ? opnd_none() : lower_expr(lw, callee, true);

    OperandVec args = {0};
    for (size_t i = 0; i < expr->call.args.len; i++)
        vec_push(lw->arena, &args, lower_expr(lw, expr->call.args.items[i], true));

    IrInstr *call = lw_emit(lw, IR_CALL, expr->loc);
    call->callee = name;
    call->a = callee_value;
    call->args = args;

    if (libc_is_noreturn(name)) {
        IrInstr *end = lw_emit(lw, IR_UNREACHABLE, expr->loc);
        end->flags |= IR_FLAG_SYNTHETIC;
        lw_mark_loops_exit(lw);
        lw->cur = lw_new_block(lw, "after.noreturn");
        return opnd_none();
    }
    if (!want_value)
        return opnd_none();
    Operand result = new_temp(lw, lw_expr_type(lw, expr));
    call->dst = result.var;
    return result;
}

static Operand lower_expr(Lowerer *lw, const Expr *expr, bool want_value)
{
    switch (expr->kind) {
    case EXPR_INT:
        return opnd_int((long long)expr->int_value);
    case EXPR_FLOAT:
        return opnd_float(expr->float_value);
    case EXPR_STRING:
        return opnd_string(expr->string);
    case EXPR_IDENT: {
        NameInfo info = lw_resolve(lw, expr->name);
        if (info.kind == NAME_CONST)
            return opnd_symbolic_int(info.value, expr->name);
        Place place = lower_place(lw, expr);
        return read_place(lw, &place, expr->loc);
    }
    case EXPR_UNARY:
        switch (expr->unary.op) {
        case UNOP_DEREF: {
            Place place = lower_place(lw, expr);
            return read_place(lw, &place, expr->loc);
        }
        case UNOP_ADDR: {
            Place place = lower_place(lw, expr->unary.operand);
            if (place.kind == PLACE_NONE)
                return lower_expr(lw, expr->unary.operand, true);
            return address_of(lw, &place, expr->loc);
        }
        case UNOP_PRE_INC: case UNOP_PRE_DEC:
        case UNOP_POST_INC: case UNOP_POST_DEC:
            return lower_inc_dec(lw, expr, want_value);
        default:
            return lower_unary_value(lw, expr);
        }
    case EXPR_BINARY: {
        if (expr->binary.op == BINOP_LOG_AND || expr->binary.op == BINOP_LOG_OR)
            return lower_logical_value(lw, expr);
        Operand a = lower_expr(lw, expr->binary.lhs, true);
        Operand b = lower_expr(lw, expr->binary.rhs, true);
        return emit_binary(lw, expr->binary.op, a, b, lw_expr_type(lw, expr), expr->loc);
    }
    case EXPR_ASSIGN:
        return lower_assign(lw, expr, want_value);
    case EXPR_TERNARY:
        return lower_ternary(lw, expr);
    case EXPR_CALL:
        return lower_call(lw, expr, want_value);
    case EXPR_INDEX:
    case EXPR_MEMBER: {
        Place place = lower_place(lw, expr);
        return read_place(lw, &place, expr->loc);
    }
    case EXPR_CAST:
        return lower_expr(lw, expr->cast.operand, want_value || !type_is_void(expr->cast.type));
    case EXPR_SIZEOF_TYPE:
        return opnd_symbolic_int(0, arena_sprintf(lw->arena, "sizeof(%s)",
                                                  type_to_string(lw->arena, expr->sizeof_type)));
    case EXPR_SIZEOF_EXPR:
        return opnd_symbolic_int(0, "sizeof(expr)");
    case EXPR_COMMA:
        lower_effect(lw, expr->comma.lhs);
        return lower_expr(lw, expr->comma.rhs, want_value);
    case EXPR_INIT_LIST:
        for (size_t i = 0; i < expr->elems.len; i++)
            lower_effect(lw, expr->elems.items[i]);
        return opnd_none();
    }
    return opnd_none();
}

Operand lower_rvalue(Lowerer *lw, const Expr *expr)
{
    return lower_expr(lw, expr, true);
}

void lower_effect(Lowerer *lw, const Expr *expr)
{
    Operand value = lower_expr(lw, expr, false);
    if (value.kind == OPND_VAR && !is_temp(lw, value)) {
        IrInstr *eval = lw_emit(lw, IR_EVAL, expr->loc);
        eval->a = value;
    }
}

static bool is_constant_initializer(Lowerer *lw, const Expr *init)
{
    long long ignored;
    if (init->kind == EXPR_STRING || init->kind == EXPR_FLOAT)
        return true;
    if (init->kind == EXPR_INIT_LIST) {
        for (size_t i = 0; i < init->elems.len; i++)
            if (!is_constant_initializer(lw, init->elems.items[i]))
                return false;
        return true;
    }
    return const_eval_int(init, &lw->unit->symbols, &ignored);
}

static void collect_init_elements(Lowerer *lw, const Expr *list, OperandVec *out)
{
    for (size_t i = 0; i < list->elems.len; i++) {
        const Expr *elem = list->elems.items[i];
        if (elem->kind == EXPR_INIT_LIST)
            collect_init_elements(lw, elem, out);
        else
            vec_push(lw->arena, out, lower_expr(lw, elem, true));
    }
}

void lower_var_init(Lowerer *lw, int var, const Expr *init, SrcLoc loc)
{
    unsigned flags = IR_FLAG_DECL_INIT;
    if (is_constant_initializer(lw, init))
        flags |= IR_FLAG_CONST_INIT;

    Type *type = ir_var(lw->fn, var)->type;
    bool whole_aggregate = init->kind == EXPR_INIT_LIST ||
                           (init->kind == EXPR_STRING && type_is_array(type));
    if (whole_aggregate) {
        IrInstr *instr;
        OperandVec elems = {0};
        if (init->kind == EXPR_INIT_LIST)
            collect_init_elements(lw, init, &elems);
        else
            vec_push(lw->arena, &elems, opnd_string(init->string));
        instr = lw_emit(lw, IR_AGG_INIT, loc);
        instr->dst = var;
        instr->args = elems;
        instr->flags |= flags;
        return;
    }
    store_to_var(lw, var, lower_expr(lw, init, true), loc, flags);
}

static int pointer_var_of(Lowerer *lw, const Expr *expr)
{
    while (expr->kind == EXPR_CAST)
        expr = expr->cast.operand;
    if (expr->kind == EXPR_ASSIGN && expr->assign.op == BINOP_NONE)
        expr = expr->assign.target;
    if (expr->kind != EXPR_IDENT)
        return -1;
    NameInfo info = lw_resolve(lw, expr->name);
    if (info.kind != NAME_VAR || !type_is_pointer(ir_var(lw->fn, info.var)->type))
        return -1;
    return info.var;
}

static bool is_null_constant(Lowerer *lw, const Expr *expr)
{
    long long value;
    return const_eval_int(expr, &lw->unit->symbols, &value) && value == 0;
}

static NullTest match_null_test(Lowerer *lw, const Expr *cond)
{
    NullTest test = {-1, false};
    if (cond->kind == EXPR_BINARY && (cond->binary.op == BINOP_EQ || cond->binary.op == BINOP_NE)) {
        const Expr *other = NULL;
        if (is_null_constant(lw, cond->binary.rhs))
            other = cond->binary.lhs;
        else if (is_null_constant(lw, cond->binary.lhs))
            other = cond->binary.rhs;
        if (other != NULL) {
            test.var = pointer_var_of(lw, other);
            test.true_means_null = cond->binary.op == BINOP_EQ;
        }
        return test;
    }
    test.var = pointer_var_of(lw, cond);
    test.true_means_null = false;
    return test;
}

void lower_cond(Lowerer *lw, const Expr *cond, BasicBlock *if_true, BasicBlock *if_false)
{
    if (cond->kind == EXPR_UNARY && cond->unary.op == UNOP_NOT) {
        lower_cond(lw, cond->unary.operand, if_false, if_true);
        return;
    }
    if (cond->kind == EXPR_BINARY && cond->binary.op == BINOP_LOG_AND) {
        BasicBlock *rhs = lw_new_block(lw, "and.rhs");
        lower_cond(lw, cond->binary.lhs, rhs, if_false);
        lw->cur = rhs;
        lower_cond(lw, cond->binary.rhs, if_true, if_false);
        return;
    }
    if (cond->kind == EXPR_BINARY && cond->binary.op == BINOP_LOG_OR) {
        BasicBlock *rhs = lw_new_block(lw, "or.rhs");
        lower_cond(lw, cond->binary.lhs, if_true, rhs);
        lw->cur = rhs;
        lower_cond(lw, cond->binary.rhs, if_true, if_false);
        return;
    }

    long long constant;
    if (const_eval_int(cond, &lw->unit->symbols, &constant)) {
        lw_jump(lw, constant ? if_true : if_false, cond->loc, IR_FLAG_SYNTHETIC);
        return;
    }

    Operand value = lower_expr(lw, cond, true);
    IrInstr *branch = lw_branch(lw, value, if_true, if_false, cond->loc);
    branch->null_test = match_null_test(lw, cond);
}
