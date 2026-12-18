#ifndef CSLINT_FRONTEND_PARSER_INTERNAL_H
#define CSLINT_FRONTEND_PARSER_INTERNAL_H

#include <setjmp.h>

#include "frontend/ast.h"
#include "frontend/token.h"
#include "util/diag.h"
#include "util/strmap.h"

typedef struct Parser {
    Arena *arena;
    const SourceFile *file;
    DiagEngine *diags;
    const Token *tokens;
    size_t count;
    size_t pos;
    TranslationUnit *unit;
    StrMap typedefs;
    StrMap struct_tags;
    jmp_buf bailout;
} Parser;

typedef struct DeclSpec {
    Type *type;
    StorageClass storage;
    SrcLoc loc;
} DeclSpec;

typedef struct Declarator {
    const char *name;
    SrcLoc loc;
    Type *type;
} Declarator;

typedef enum DeclaratorMode {
    DECLARATOR_NAMED,
    DECLARATOR_ABSTRACT,
    DECLARATOR_EITHER,
} DeclaratorMode;

const Token *parser_peek(const Parser *p, size_t ahead);
const Token *parser_cur(const Parser *p);
bool parser_at(const Parser *p, TokenKind kind);
const Token *parser_advance(Parser *p);
bool parser_accept(Parser *p, TokenKind kind);
const Token *parser_expect(Parser *p, TokenKind kind, const char *context);
const char *parser_token_text(Parser *p, const Token *tok);
CSLINT_NORETURN void parser_error(Parser *p, SrcLoc loc, const char *fmt, ...)
    CSLINT_PRINTF(3, 4);
GlobalSymbol *parser_declare_global(Parser *p, GlobalKind kind, const char *name, Type *type,
                                    SrcLoc loc);

bool parser_starts_type_name(const Parser *p);
bool parser_starts_declaration(const Parser *p);
void parse_decl_specifiers(Parser *p, DeclSpec *spec);
Declarator parse_declarator(Parser *p, Type *base, DeclaratorMode mode);
Type *parse_type_name(Parser *p);
Stmt *parse_declaration_stmt(Parser *p);

Expr *parse_expr(Parser *p);
Expr *parse_assignment_expr(Parser *p);
Expr *parse_conditional_expr(Parser *p);
Expr *parse_initializer(Parser *p);

Stmt *parse_statement(Parser *p);
Stmt *parse_block(Parser *p);

#endif
