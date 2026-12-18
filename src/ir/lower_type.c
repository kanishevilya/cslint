#include "ir/lower_internal.h"

static Type *unknown_type(Lowerer *lw)
{
    return type_new(lw->arena, TY_UNKNOWN);
}

static Type *int_type(Lowerer *lw)
{
    return type_new(lw->arena, TY_INT);
}

static Type *element_type(Lowerer *lw, const Type *type)
{
    if ((type_is_pointer(type) || type_is_array(type)) && type->base != NULL)
        return type->base;
    return unknown_type(lw);
}

static Type *ident_type(Lowerer *lw, const char *name)
{
    NameInfo info = lw_resolve(lw, name);
    if (info.kind == NAME_CONST)
        return int_type(lw);
    Type *type = ir_var(lw->fn, info.var)->type;
    return type ? type : unknown_type(lw);
}

static Type *binary_type(Lowerer *lw, const Expr *expr)
{
    switch (expr->binary.op) {
    case BINOP_LT: case BINOP_GT: case BINOP_LE: case BINOP_GE:
    case BINOP_EQ: case BINOP_NE: case BINOP_LOG_AND: case BINOP_LOG_OR:
        return int_type(lw);
    case BINOP_ADD:
    case BINOP_SUB: {
        Type *lhs = lw_expr_type(lw, expr->binary.lhs);
        Type *rhs = lw_expr_type(lw, expr->binary.rhs);
        bool lp = type_is_pointer(lhs) || type_is_array(lhs);
        bool rp = type_is_pointer(rhs) || type_is_array(rhs);
        if (lp && rp)
            return type_new(lw->arena, TY_LONG);
        if (lp)
            return type_is_array(lhs) ? type_pointer_to(lw->arena, lhs->base) : lhs;
        if (rp)
            return type_is_array(rhs) ? type_pointer_to(lw->arena, rhs->base) : rhs;
        return lhs;
    }
    default:
        return lw_expr_type(lw, expr->binary.lhs);
    }
}

Type *lw_expr_type(Lowerer *lw, const Expr *expr)
{
    switch (expr->kind) {
    case EXPR_INT:
        return int_type(lw);
    case EXPR_FLOAT:
        return type_new(lw->arena, TY_DOUBLE);
    case EXPR_STRING:
        return type_pointer_to(lw->arena, type_new(lw->arena, TY_CHAR));
    case EXPR_IDENT:
        return ident_type(lw, expr->name);
    case EXPR_UNARY:
        switch (expr->unary.op) {
        case UNOP_DEREF:
            return element_type(lw, lw_expr_type(lw, expr->unary.operand));
        case UNOP_ADDR:
            return type_pointer_to(lw->arena, lw_expr_type(lw, expr->unary.operand));
        case UNOP_NOT:
            return int_type(lw);
        default:
            return lw_expr_type(lw, expr->unary.operand);
        }
    case EXPR_BINARY:
        return binary_type(lw, expr);
    case EXPR_ASSIGN:
        return lw_expr_type(lw, expr->assign.target);
    case EXPR_TERNARY:
        return lw_expr_type(lw, expr->ternary.then_expr);
    case EXPR_CALL: {
        if (expr->call.callee->kind == EXPR_IDENT) {
            const GlobalSymbol *sym = strmap_get(&lw->unit->symbols, expr->call.callee->name);
            if (sym != NULL && sym->type != NULL && sym->type->kind == TY_FUNC && sym->type->base)
                return sym->type->base;
            return unknown_type(lw);
        }
        Type *callee = lw_expr_type(lw, expr->call.callee);
        if (callee->kind == TY_POINTER && callee->base && callee->base->kind == TY_FUNC)
            callee = callee->base;
        return callee->kind == TY_FUNC && callee->base ? callee->base : unknown_type(lw);
    }
    case EXPR_INDEX: {
        Type *base = lw_expr_type(lw, expr->index.base);
        if (type_is_pointer(base) || type_is_array(base))
            return element_type(lw, base);
        return element_type(lw, lw_expr_type(lw, expr->index.index));
    }
    case EXPR_MEMBER: {
        Type *base = lw_expr_type(lw, expr->member.base);
        if (expr->member.arrow)
            base = element_type(lw, base);
        Type *field = type_field(base, expr->member.field);
        return field ? field : unknown_type(lw);
    }
    case EXPR_CAST:
        return expr->cast.type;
    case EXPR_SIZEOF_TYPE:
    case EXPR_SIZEOF_EXPR: {
        Type *size = type_new(lw->arena, TY_LONG);
        size->is_unsigned = true;
        return size;
    }
    case EXPR_COMMA:
        return lw_expr_type(lw, expr->comma.rhs);
    case EXPR_INIT_LIST:
        return unknown_type(lw);
    }
    return unknown_type(lw);
}
