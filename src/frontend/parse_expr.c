#include "frontend/parser_internal.h"

#include <string.h>

typedef struct BinaryOpInfo {
    TokenKind token;
    BinaryOp op;
    int precedence;
} BinaryOpInfo;

static const BinaryOpInfo binary_ops[] = {
    {TOK_OR_OR, BINOP_LOG_OR, 1},
    {TOK_AND_AND, BINOP_LOG_AND, 2},
    {TOK_PIPE, BINOP_BIT_OR, 3},
    {TOK_CARET, BINOP_BIT_XOR, 4},
    {TOK_AMP, BINOP_BIT_AND, 5},
    {TOK_EQ, BINOP_EQ, 6},
    {TOK_NE, BINOP_NE, 6},
    {TOK_LT, BINOP_LT, 7},
    {TOK_GT, BINOP_GT, 7},
    {TOK_LE, BINOP_LE, 7},
    {TOK_GE, BINOP_GE, 7},
    {TOK_SHL, BINOP_SHL, 8},
    {TOK_SHR, BINOP_SHR, 8},
    {TOK_PLUS, BINOP_ADD, 9},
    {TOK_MINUS, BINOP_SUB, 9},
    {TOK_STAR, BINOP_MUL, 10},
    {TOK_SLASH, BINOP_DIV, 10},
    {TOK_PERCENT, BINOP_MOD, 10},
};

static const BinaryOpInfo *find_binary_op(TokenKind kind)
{
    for (size_t i = 0; i < ARRAY_LEN(binary_ops); i++)
        if (binary_ops[i].token == kind)
            return &binary_ops[i];
    return NULL;
}

static bool assignment_op(TokenKind kind, BinaryOp *op)
{
    switch (kind) {
    case TOK_ASSIGN:         *op = BINOP_NONE; return true;
    case TOK_PLUS_ASSIGN:    *op = BINOP_ADD; return true;
    case TOK_MINUS_ASSIGN:   *op = BINOP_SUB; return true;
    case TOK_STAR_ASSIGN:    *op = BINOP_MUL; return true;
    case TOK_SLASH_ASSIGN:   *op = BINOP_DIV; return true;
    case TOK_PERCENT_ASSIGN: *op = BINOP_MOD; return true;
    case TOK_AMP_ASSIGN:     *op = BINOP_BIT_AND; return true;
    case TOK_PIPE_ASSIGN:    *op = BINOP_BIT_OR; return true;
    case TOK_CARET_ASSIGN:   *op = BINOP_BIT_XOR; return true;
    case TOK_SHL_ASSIGN:     *op = BINOP_SHL; return true;
    case TOK_SHR_ASSIGN:     *op = BINOP_SHR; return true;
    default:                 return false;
    }
}

static Expr *parse_cast_expr(Parser *p);

static Expr *parse_string_literal(Parser *p)
{
    const Token *first = parser_advance(p);
    Expr *e = expr_new(p->arena, EXPR_STRING, first->loc);
    const char *text = parser_token_text(p, first);
    while (parser_at(p, TOK_STRING_LIT))
        text = arena_sprintf(p->arena, "%s %s", text, parser_token_text(p, parser_advance(p)));
    e->string = text;
    return e;
}

static Expr *parse_primary(Parser *p)
{
    const Token *tok = parser_cur(p);
    Expr *e;

    switch (tok->kind) {
    case TOK_INT_LIT:
    case TOK_CHAR_LIT:
        parser_advance(p);
        e = expr_new(p->arena, EXPR_INT, tok->loc);
        e->int_value = tok->int_value;
        return e;
    case TOK_FLOAT_LIT:
        parser_advance(p);
        e = expr_new(p->arena, EXPR_FLOAT, tok->loc);
        e->float_value = tok->float_value;
        return e;
    case TOK_STRING_LIT:
        return parse_string_literal(p);
    case TOK_IDENT:
        parser_advance(p);
        e = expr_new(p->arena, EXPR_IDENT, tok->loc);
        e->name = parser_token_text(p, tok);
        return e;
    case TOK_LPAREN:
        parser_advance(p);
        e = parse_expr(p);
        parser_expect(p, TOK_RPAREN, "to close the parenthesized expression");
        return e;
    case TOK_EOF:
        parser_error(p, tok->loc, "expected expression, but reached end of file");
    default:
        parser_error(p, tok->loc, "expected expression, found '%.*s'", (int)tok->length, tok->start);
    }
}

static Expr *parse_postfix_expr(Parser *p)
{
    Expr *e = parse_primary(p);
    for (;;) {
        const Token *tok = parser_cur(p);
        if (parser_accept(p, TOK_LBRACKET)) {
            Expr *index = expr_new(p->arena, EXPR_INDEX, e->loc);
            index->index.base = e;
            index->index.index = parse_expr(p);
            parser_expect(p, TOK_RBRACKET, "to close the array subscript");
            e = index;
        } else if (parser_accept(p, TOK_LPAREN)) {
            Expr *call = expr_new(p->arena, EXPR_CALL, e->loc);
            call->call.callee = e;
            if (!parser_at(p, TOK_RPAREN)) {
                do {
                    vec_push(p->arena, &call->call.args, parse_assignment_expr(p));
                } while (parser_accept(p, TOK_COMMA));
            }
            parser_expect(p, TOK_RPAREN, "to close the argument list");
            e = call;
        } else if (tok->kind == TOK_DOT || tok->kind == TOK_ARROW) {
            parser_advance(p);
            const Token *field = parser_expect(p, TOK_IDENT, "after member access operator");
            Expr *member = expr_new(p->arena, EXPR_MEMBER, e->loc);
            member->member.base = e;
            member->member.field = parser_token_text(p, field);
            member->member.arrow = tok->kind == TOK_ARROW;
            e = member;
        } else if (tok->kind == TOK_INC || tok->kind == TOK_DEC) {
            parser_advance(p);
            Expr *post = expr_new(p->arena, EXPR_UNARY, e->loc);
            post->unary.op = tok->kind == TOK_INC ? UNOP_POST_INC : UNOP_POST_DEC;
            post->unary.operand = e;
            e = post;
        } else {
            return e;
        }
    }
}

static Expr *make_unary(Parser *p, UnaryOp op, SrcLoc loc, Expr *operand)
{
    Expr *e = expr_new(p->arena, EXPR_UNARY, loc);
    e->unary.op = op;
    e->unary.operand = operand;
    return e;
}

static bool at_parenthesized_type(const Parser *p)
{
    if (!parser_at(p, TOK_LPAREN))
        return false;
    Parser probe = *p;
    probe.pos++;
    return parser_starts_type_name(&probe);
}

static Expr *parse_unary_expr(Parser *p)
{
    const Token *tok = parser_cur(p);
    switch (tok->kind) {
    case TOK_INC:
        parser_advance(p);
        return make_unary(p, UNOP_PRE_INC, tok->loc, parse_unary_expr(p));
    case TOK_DEC:
        parser_advance(p);
        return make_unary(p, UNOP_PRE_DEC, tok->loc, parse_unary_expr(p));
    case TOK_AMP:
        parser_advance(p);
        return make_unary(p, UNOP_ADDR, tok->loc, parse_cast_expr(p));
    case TOK_STAR:
        parser_advance(p);
        return make_unary(p, UNOP_DEREF, tok->loc, parse_cast_expr(p));
    case TOK_PLUS:
        parser_advance(p);
        return make_unary(p, UNOP_PLUS, tok->loc, parse_cast_expr(p));
    case TOK_MINUS:
        parser_advance(p);
        return make_unary(p, UNOP_NEG, tok->loc, parse_cast_expr(p));
    case TOK_TILDE:
        parser_advance(p);
        return make_unary(p, UNOP_BITNOT, tok->loc, parse_cast_expr(p));
    case TOK_BANG:
        parser_advance(p);
        return make_unary(p, UNOP_NOT, tok->loc, parse_cast_expr(p));
    case TOK_KW_SIZEOF: {
        parser_advance(p);
        if (at_parenthesized_type(p)) {
            parser_advance(p);
            Expr *e = expr_new(p->arena, EXPR_SIZEOF_TYPE, tok->loc);
            e->sizeof_type = parse_type_name(p);
            parser_expect(p, TOK_RPAREN, "after type name in sizeof");
            return e;
        }
        Expr *e = expr_new(p->arena, EXPR_SIZEOF_EXPR, tok->loc);
        e->sizeof_expr = parse_unary_expr(p);
        return e;
    }
    default:
        return parse_postfix_expr(p);
    }
}

static Expr *parse_cast_expr(Parser *p)
{
    if (at_parenthesized_type(p)) {
        const Token *open = parser_advance(p);
        Type *type = parse_type_name(p);
        parser_expect(p, TOK_RPAREN, "after type name in cast");
        if (parser_at(p, TOK_LBRACE))
            parser_error(p, open->loc, "compound literals are not supported");
        Expr *e = expr_new(p->arena, EXPR_CAST, open->loc);
        e->cast.type = type;
        e->cast.operand = parse_cast_expr(p);
        return e;
    }
    return parse_unary_expr(p);
}

static Expr *parse_binary_expr(Parser *p, int min_precedence)
{
    Expr *lhs = parse_cast_expr(p);
    for (;;) {
        const BinaryOpInfo *info = find_binary_op(parser_cur(p)->kind);
        if (info == NULL || info->precedence < min_precedence)
            return lhs;
        parser_advance(p);
        Expr *rhs = parse_binary_expr(p, info->precedence + 1);
        Expr *e = expr_new(p->arena, EXPR_BINARY, lhs->loc);
        e->binary.op = info->op;
        e->binary.lhs = lhs;
        e->binary.rhs = rhs;
        lhs = e;
    }
}

Expr *parse_conditional_expr(Parser *p)
{
    Expr *cond = parse_binary_expr(p, 1);
    if (!parser_accept(p, TOK_QUESTION))
        return cond;
    Expr *e = expr_new(p->arena, EXPR_TERNARY, cond->loc);
    e->ternary.cond = cond;
    e->ternary.then_expr = parse_expr(p);
    parser_expect(p, TOK_COLON, "in conditional expression");
    e->ternary.else_expr = parse_conditional_expr(p);
    return e;
}

Expr *parse_assignment_expr(Parser *p)
{
    Expr *target = parse_conditional_expr(p);
    BinaryOp op;
    if (!assignment_op(parser_cur(p)->kind, &op))
        return target;
    parser_advance(p);
    Expr *e = expr_new(p->arena, EXPR_ASSIGN, target->loc);
    e->assign.op = op;
    e->assign.target = target;
    e->assign.value = parse_assignment_expr(p);
    return e;
}

Expr *parse_expr(Parser *p)
{
    Expr *e = parse_assignment_expr(p);
    while (parser_at(p, TOK_COMMA)) {
        parser_advance(p);
        Expr *comma = expr_new(p->arena, EXPR_COMMA, e->loc);
        comma->comma.lhs = e;
        comma->comma.rhs = parse_assignment_expr(p);
        e = comma;
    }
    return e;
}

Expr *parse_initializer(Parser *p)
{
    if (!parser_at(p, TOK_LBRACE))
        return parse_assignment_expr(p);

    const Token *open = parser_advance(p);
    Expr *list = expr_new(p->arena, EXPR_INIT_LIST, open->loc);
    while (!parser_at(p, TOK_RBRACE)) {
        if (parser_accept(p, TOK_DOT)) {
            parser_expect(p, TOK_IDENT, "after '.' in designated initializer");
            parser_expect(p, TOK_ASSIGN, "after designator");
        } else if (parser_accept(p, TOK_LBRACKET)) {
            parse_conditional_expr(p);
            parser_expect(p, TOK_RBRACKET, "after array designator");
            parser_expect(p, TOK_ASSIGN, "after designator");
        }
        vec_push(p->arena, &list->elems, parse_initializer(p));
        if (!parser_accept(p, TOK_COMMA))
            break;
    }
    parser_expect(p, TOK_RBRACE, "to close the initializer list");
    return list;
}
