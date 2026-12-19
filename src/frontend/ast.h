#ifndef CSLINT_FRONTEND_AST_H
#define CSLINT_FRONTEND_AST_H

#include <stdbool.h>
#include <stdio.h>

#include "frontend/types.h"
#include "util/arena.h"
#include "util/source.h"
#include "util/strmap.h"
#include "util/vec.h"

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef VEC(Expr *) ExprVec;
typedef VEC(Stmt *) StmtVec;

typedef enum ExprKind {
    EXPR_INT,
    EXPR_FLOAT,
    EXPR_STRING,
    EXPR_IDENT,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_ASSIGN,
    EXPR_TERNARY,
    EXPR_CALL,
    EXPR_INDEX,
    EXPR_MEMBER,
    EXPR_CAST,
    EXPR_SIZEOF_TYPE,
    EXPR_SIZEOF_EXPR,
    EXPR_COMMA,
    EXPR_INIT_LIST,
} ExprKind;

typedef enum UnaryOp {
    UNOP_NEG,
    UNOP_PLUS,
    UNOP_NOT,
    UNOP_BITNOT,
    UNOP_DEREF,
    UNOP_ADDR,
    UNOP_PRE_INC,
    UNOP_PRE_DEC,
    UNOP_POST_INC,
    UNOP_POST_DEC,
} UnaryOp;

typedef enum BinaryOp {
    BINOP_NONE,
    BINOP_ADD,
    BINOP_SUB,
    BINOP_MUL,
    BINOP_DIV,
    BINOP_MOD,
    BINOP_SHL,
    BINOP_SHR,
    BINOP_LT,
    BINOP_GT,
    BINOP_LE,
    BINOP_GE,
    BINOP_EQ,
    BINOP_NE,
    BINOP_BIT_AND,
    BINOP_BIT_OR,
    BINOP_BIT_XOR,
    BINOP_LOG_AND,
    BINOP_LOG_OR,
} BinaryOp;

struct Expr {
    ExprKind kind;
    SrcLoc loc;
    union {
        unsigned long long int_value;
        double float_value;
        const char *string;
        const char *name;
        struct { UnaryOp op; Expr *operand; } unary;
        struct { BinaryOp op; Expr *lhs; Expr *rhs; } binary;
        struct { BinaryOp op; Expr *target; Expr *value; } assign;
        struct { Expr *cond; Expr *then_expr; Expr *else_expr; } ternary;
        struct { Expr *callee; ExprVec args; } call;
        struct { Expr *base; Expr *index; } index;
        struct { Expr *base; const char *field; bool arrow; } member;
        struct { Type *type; Expr *operand; } cast;
        Type *sizeof_type;
        Expr *sizeof_expr;
        struct { Expr *lhs; Expr *rhs; } comma;
        ExprVec elems;
    };
};

typedef enum StorageClass {
    STORAGE_NONE,
    STORAGE_STATIC,
    STORAGE_EXTERN,
    STORAGE_TYPEDEF,
} StorageClass;

typedef struct VarDecl {
    const char *name;
    Type *type;
    Expr *init;
    StorageClass storage;
    SrcLoc loc;
} VarDecl;

typedef VEC(VarDecl *) VarDeclVec;

typedef enum StmtKind {
    STMT_BLOCK,
    STMT_DECL,
    STMT_EXPR,
    STMT_IF,
    STMT_WHILE,
    STMT_DO_WHILE,
    STMT_FOR,
    STMT_BREAK,
    STMT_CONTINUE,
    STMT_RETURN,
    STMT_SWITCH,
    STMT_CASE,
    STMT_DEFAULT,
    STMT_EMPTY,
} StmtKind;

struct Stmt {
    StmtKind kind;
    SrcLoc loc;
    union {
        struct { StmtVec items; SrcLoc end_loc; } block;
        VarDeclVec decls;
        Expr *expr;
        struct { Expr *cond; Stmt *then_stmt; Stmt *else_stmt; } if_;
        struct { Expr *cond; Stmt *body; } while_;
        struct { Stmt *init; Expr *cond; Expr *step; Stmt *body; } for_;
        Expr *return_value;
        struct { Expr *cond; Stmt *body; } switch_;
        struct { Expr *value; Stmt *body; } case_;
    };
};

typedef struct FuncDef {
    const char *name;
    const SourceFile *file;
    Type *type;
    Stmt *body;
    bool is_static;
    SrcLoc loc;
    SrcLoc end_loc;
} FuncDef;

typedef VEC(FuncDef *) FuncDefVec;

typedef enum GlobalKind {
    GLOBAL_FUNC,
    GLOBAL_VAR,
    GLOBAL_ENUM_CONST,
} GlobalKind;

typedef struct GlobalSymbol {
    GlobalKind kind;
    const char *name;
    Type *type;
    long long value;
    SrcLoc loc;
} GlobalSymbol;

typedef struct TranslationUnit {
    const SourceFile *file;
    FuncDefVec funcs;
    VarDeclVec globals;
    StrMap symbols;
} TranslationUnit;

Expr *expr_new(Arena *arena, ExprKind kind, SrcLoc loc);
Stmt *stmt_new(Arena *arena, StmtKind kind, SrcLoc loc);

const char *unary_op_name(UnaryOp op);
const char *binary_op_name(BinaryOp op);

void ast_dump_unit(FILE *out, const TranslationUnit *unit, Arena *arena);

#endif
