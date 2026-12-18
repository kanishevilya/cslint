#include "frontend/parser_internal.h"

#include <stdio.h>

Stmt *parse_block(Parser *p)
{
    const Token *open = parser_expect(p, TOK_LBRACE, "to start a block");
    Stmt *block = stmt_new(p->arena, STMT_BLOCK, open->loc);
    while (!parser_at(p, TOK_RBRACE)) {
        if (parser_at(p, TOK_EOF))
            parser_error(p, open->loc, "unterminated block: missing '}'");
        Stmt *item = parser_starts_declaration(p) ? parse_declaration_stmt(p) : parse_statement(p);
        vec_push(p->arena, &block->block.items, item);
    }
    block->block.end_loc = parser_advance(p)->loc;
    return block;
}

static Expr *parse_paren_condition(Parser *p, const char *keyword)
{
    char context[64];
    snprintf(context, sizeof(context), "after '%s'", keyword);
    parser_expect(p, TOK_LPAREN, context);
    Expr *cond = parse_expr(p);
    snprintf(context, sizeof(context), "to close the '%s' condition", keyword);
    parser_expect(p, TOK_RPAREN, context);
    return cond;
}

static Stmt *parse_if(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_IF, loc);
    s->if_.cond = parse_paren_condition(p, "if");
    s->if_.then_stmt = parse_statement(p);
    if (parser_accept(p, TOK_KW_ELSE))
        s->if_.else_stmt = parse_statement(p);
    return s;
}

static Stmt *parse_while(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_WHILE, loc);
    s->while_.cond = parse_paren_condition(p, "while");
    s->while_.body = parse_statement(p);
    return s;
}

static Stmt *parse_do_while(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_DO_WHILE, loc);
    s->while_.body = parse_statement(p);
    parser_expect(p, TOK_KW_WHILE, "after the body of 'do'");
    s->while_.cond = parse_paren_condition(p, "while");
    parser_expect(p, TOK_SEMI, "after 'do ... while (...)'");
    return s;
}

static Stmt *parse_for(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_FOR, loc);
    parser_expect(p, TOK_LPAREN, "after 'for'");

    if (parser_starts_declaration(p)) {
        s->for_.init = parse_declaration_stmt(p);
    } else if (!parser_accept(p, TOK_SEMI)) {
        const Token *start = parser_cur(p);
        Stmt *init = stmt_new(p->arena, STMT_EXPR, start->loc);
        init->expr = parse_expr(p);
        parser_expect(p, TOK_SEMI, "after the 'for' initializer");
        s->for_.init = init;
    }

    if (!parser_at(p, TOK_SEMI))
        s->for_.cond = parse_expr(p);
    parser_expect(p, TOK_SEMI, "after the 'for' condition");
    if (!parser_at(p, TOK_RPAREN))
        s->for_.step = parse_expr(p);
    parser_expect(p, TOK_RPAREN, "to close the 'for' header");

    s->for_.body = parse_statement(p);
    return s;
}

static Stmt *parse_switch(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_SWITCH, loc);
    s->switch_.cond = parse_paren_condition(p, "switch");
    s->switch_.body = parse_statement(p);
    return s;
}

static Stmt *parse_labeled_body(Parser *p)
{
    if (parser_at(p, TOK_RBRACE))
        return stmt_new(p->arena, STMT_EMPTY, parser_cur(p)->loc);
    if (parser_starts_declaration(p))
        return parse_declaration_stmt(p);
    return parse_statement(p);
}

static Stmt *parse_case(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_CASE, loc);
    s->case_.value = parse_conditional_expr(p);
    parser_expect(p, TOK_COLON, "after 'case' value");
    s->case_.body = parse_labeled_body(p);
    return s;
}

static Stmt *parse_default(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_DEFAULT, loc);
    parser_expect(p, TOK_COLON, "after 'default'");
    s->case_.body = parse_labeled_body(p);
    return s;
}

static Stmt *parse_return(Parser *p, SrcLoc loc)
{
    Stmt *s = stmt_new(p->arena, STMT_RETURN, loc);
    if (!parser_at(p, TOK_SEMI))
        s->return_value = parse_expr(p);
    parser_expect(p, TOK_SEMI, "after 'return'");
    return s;
}

static Stmt *parse_jump(Parser *p, StmtKind kind, SrcLoc loc, const char *keyword)
{
    char context[32];
    snprintf(context, sizeof(context), "after '%s'", keyword);
    parser_expect(p, TOK_SEMI, context);
    return stmt_new(p->arena, kind, loc);
}

Stmt *parse_statement(Parser *p)
{
    const Token *tok = parser_cur(p);
    SrcLoc loc = tok->loc;

    switch (tok->kind) {
    case TOK_LBRACE:      return parse_block(p);
    case TOK_SEMI:        parser_advance(p); return stmt_new(p->arena, STMT_EMPTY, loc);
    case TOK_KW_IF:       parser_advance(p); return parse_if(p, loc);
    case TOK_KW_WHILE:    parser_advance(p); return parse_while(p, loc);
    case TOK_KW_DO:       parser_advance(p); return parse_do_while(p, loc);
    case TOK_KW_FOR:      parser_advance(p); return parse_for(p, loc);
    case TOK_KW_SWITCH:   parser_advance(p); return parse_switch(p, loc);
    case TOK_KW_CASE:     parser_advance(p); return parse_case(p, loc);
    case TOK_KW_DEFAULT:  parser_advance(p); return parse_default(p, loc);
    case TOK_KW_RETURN:   parser_advance(p); return parse_return(p, loc);
    case TOK_KW_BREAK:    parser_advance(p); return parse_jump(p, STMT_BREAK, loc, "break");
    case TOK_KW_CONTINUE: parser_advance(p); return parse_jump(p, STMT_CONTINUE, loc, "continue");
    case TOK_KW_GOTO:
        parser_error(p, loc, "'goto' is not supported by cslint");
    default:
        break;
    }

    if (tok->kind == TOK_IDENT && parser_peek(p, 1)->kind == TOK_COLON)
        parser_error(p, loc, "labels are not supported by cslint (no 'goto')");
    if (parser_starts_declaration(p))
        parser_error(p, loc, "a declaration is not allowed here; wrap it in a block");

    Stmt *s = stmt_new(p->arena, STMT_EXPR, loc);
    s->expr = parse_expr(p);
    parser_expect(p, TOK_SEMI, "after expression");
    return s;
}
