#include "frontend/const_eval.h"

#include <limits.h>
#include <string.h>

static bool eval_ident(const char *name, const StrMap *symbols, long long *out)
{
    if (strcmp(name, "NULL") == 0 || strcmp(name, "false") == 0) {
        *out = 0;
        return true;
    }
    if (strcmp(name, "true") == 0) {
        *out = 1;
        return true;
    }
    if (symbols != NULL) {
        const GlobalSymbol *sym = strmap_get(symbols, name);
        if (sym != NULL && sym->kind == GLOBAL_ENUM_CONST) {
            *out = sym->value;
            return true;
        }
    }
    return false;
}

#define WRAP(op) ((long long)((unsigned long long)a op (unsigned long long)b))

static bool eval_binary(BinaryOp op, long long a, long long b, long long *out)
{
    switch (op) {
    case BINOP_ADD:     *out = WRAP(+); return true;
    case BINOP_SUB:     *out = WRAP(-); return true;
    case BINOP_MUL:     *out = WRAP(*); return true;
    case BINOP_DIV:     if (b == 0 || (b == -1 && a == LLONG_MIN)) return false; *out = a / b; return true;
    case BINOP_MOD:     if (b == 0 || b == -1) return false; *out = a % b; return true;
    case BINOP_SHL:     if (b < 0 || b > 62) return false; *out = (long long)((unsigned long long)a << b); return true;
    case BINOP_SHR:     if (b < 0 || b > 62) return false; *out = a >> b; return true;
    case BINOP_LT:      *out = a < b; return true;
    case BINOP_GT:      *out = a > b; return true;
    case BINOP_LE:      *out = a <= b; return true;
    case BINOP_GE:      *out = a >= b; return true;
    case BINOP_EQ:      *out = a == b; return true;
    case BINOP_NE:      *out = a != b; return true;
    case BINOP_BIT_AND: *out = a & b; return true;
    case BINOP_BIT_OR:  *out = a | b; return true;
    case BINOP_BIT_XOR: *out = a ^ b; return true;
    case BINOP_LOG_AND: *out = a && b; return true;
    case BINOP_LOG_OR:  *out = a || b; return true;
    case BINOP_NONE:    return false;
    }
    return false;
}

bool const_eval_int(const Expr *expr, const StrMap *symbols, long long *out)
{
    long long a, b;
    if (expr == NULL)
        return false;

    switch (expr->kind) {
    case EXPR_INT:
        *out = (long long)expr->int_value;
        return true;
    case EXPR_IDENT:
        return eval_ident(expr->name, symbols, out);
    case EXPR_CAST:
        if (type_is_integer(expr->cast.type) || type_is_pointer(expr->cast.type))
            return const_eval_int(expr->cast.operand, symbols, out);
        return false;
    case EXPR_UNARY:
        if (!const_eval_int(expr->unary.operand, symbols, &a))
            return false;
        switch (expr->unary.op) {
        case UNOP_NEG:    *out = (long long)(0ull - (unsigned long long)a); return true;
        case UNOP_PLUS:   *out = a; return true;
        case UNOP_NOT:    *out = !a; return true;
        case UNOP_BITNOT: *out = ~a; return true;
        default:          return false;
        }
    case EXPR_BINARY:
        if (expr->binary.op == BINOP_LOG_AND || expr->binary.op == BINOP_LOG_OR) {
            if (!const_eval_int(expr->binary.lhs, symbols, &a))
                return false;
            if (expr->binary.op == BINOP_LOG_AND && !a) { *out = 0; return true; }
            if (expr->binary.op == BINOP_LOG_OR && a)   { *out = 1; return true; }
            if (!const_eval_int(expr->binary.rhs, symbols, &b))
                return false;
            *out = b != 0;
            return true;
        }
        if (!const_eval_int(expr->binary.lhs, symbols, &a) ||
            !const_eval_int(expr->binary.rhs, symbols, &b))
            return false;
        return eval_binary(expr->binary.op, a, b, out);
    case EXPR_TERNARY:
        if (!const_eval_int(expr->ternary.cond, symbols, &a))
            return false;
        return const_eval_int(a ? expr->ternary.then_expr : expr->ternary.else_expr, symbols, out);
    case EXPR_COMMA:
        return const_eval_int(expr->comma.rhs, symbols, out);
    default:
        return false;
    }
}
