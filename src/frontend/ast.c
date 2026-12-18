#include "frontend/ast.h"

Expr *expr_new(Arena *arena, ExprKind kind, SrcLoc loc)
{
    Expr *e = ARENA_NEW(arena, Expr);
    e->kind = kind;
    e->loc = loc;
    return e;
}

Stmt *stmt_new(Arena *arena, StmtKind kind, SrcLoc loc)
{
    Stmt *s = ARENA_NEW(arena, Stmt);
    s->kind = kind;
    s->loc = loc;
    return s;
}

const char *unary_op_name(UnaryOp op)
{
    switch (op) {
    case UNOP_NEG:      return "-";
    case UNOP_PLUS:     return "+";
    case UNOP_NOT:      return "!";
    case UNOP_BITNOT:   return "~";
    case UNOP_DEREF:    return "*";
    case UNOP_ADDR:     return "&";
    case UNOP_PRE_INC:  return "++";
    case UNOP_PRE_DEC:  return "--";
    case UNOP_POST_INC: return "++ (post)";
    case UNOP_POST_DEC: return "-- (post)";
    }
    return "?";
}

const char *binary_op_name(BinaryOp op)
{
    switch (op) {
    case BINOP_NONE:    return "=";
    case BINOP_ADD:     return "+";
    case BINOP_SUB:     return "-";
    case BINOP_MUL:     return "*";
    case BINOP_DIV:     return "/";
    case BINOP_MOD:     return "%";
    case BINOP_SHL:     return "<<";
    case BINOP_SHR:     return ">>";
    case BINOP_LT:      return "<";
    case BINOP_GT:      return ">";
    case BINOP_LE:      return "<=";
    case BINOP_GE:      return ">=";
    case BINOP_EQ:      return "==";
    case BINOP_NE:      return "!=";
    case BINOP_BIT_AND: return "&";
    case BINOP_BIT_OR:  return "|";
    case BINOP_BIT_XOR: return "^";
    case BINOP_LOG_AND: return "&&";
    case BINOP_LOG_OR:  return "||";
    }
    return "?";
}
