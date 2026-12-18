/*
 * Abstract syntax tree.
 *
 * Every node carries the source location of its first token. Nodes are
 * allocated from an arena and never freed individually. Variant data lives
 * in anonymous unions (C11), so a binary expression is accessed as
 * e->binary.lhs and an if statement as s->if_.cond.
 */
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

/* ------------------------------------------------------------------------ */
/* Expressions                                                              */
/* ------------------------------------------------------------------------ */

typedef enum ExprKind {
    EXPR_INT,          /* 42, 'a' (character literals are folded to ints) */
    EXPR_FLOAT,        /* 3.14 */
    EXPR_STRING,       /* "text" */
    EXPR_IDENT,        /* x */
    EXPR_UNARY,        /* -x, !x, *p, &x, ++x, x++ */
    EXPR_BINARY,       /* a + b, a && b */
    EXPR_ASSIGN,       /* a = b, a += b */
    EXPR_TERNARY,      /* c ? a : b */
    EXPR_CALL,         /* f(a, b) */
    EXPR_INDEX,        /* a[i] */
    EXPR_MEMBER,       /* s.f, p->f */
    EXPR_CAST,         /* (int)x */
    EXPR_SIZEOF_TYPE,  /* sizeof(int) */
    EXPR_SIZEOF_EXPR,  /* sizeof x */
    EXPR_COMMA,        /* a, b */
    EXPR_INIT_LIST,    /* {1, 2, 3} — only inside initializers */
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
    BINOP_NONE,        /* plain '=' in an assignment */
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
        unsigned long long int_value;                    /* EXPR_INT */
        double float_value;                              /* EXPR_FLOAT */
        const char *string;                              /* EXPR_STRING (raw, with quotes) */
        const char *name;                                /* EXPR_IDENT */
        struct { UnaryOp op; Expr *operand; } unary;
        struct { BinaryOp op; Expr *lhs; Expr *rhs; } binary;
        struct { BinaryOp op; Expr *target; Expr *value; } assign;
        struct { Expr *cond; Expr *then_expr; Expr *else_expr; } ternary;
        struct { Expr *callee; ExprVec args; } call;
        struct { Expr *base; Expr *index; } index;
        struct { Expr *base; const char *field; bool arrow; } member;
        struct { Type *type; Expr *operand; } cast;
        Type *sizeof_type;                               /* EXPR_SIZEOF_TYPE */
        Expr *sizeof_expr;                               /* EXPR_SIZEOF_EXPR */
        struct { Expr *lhs; Expr *rhs; } comma;
        ExprVec elems;                                   /* EXPR_INIT_LIST */
    };
};

/* ------------------------------------------------------------------------ */
/* Declarations and statements                                              */
/* ------------------------------------------------------------------------ */

typedef enum StorageClass {
    STORAGE_NONE,
    STORAGE_STATIC,
    STORAGE_EXTERN,
    STORAGE_TYPEDEF,
} StorageClass;

typedef struct VarDecl {
    const char *name;
    Type *type;
    Expr *init;            /* NULL if there is no initializer */
    StorageClass storage;
    SrcLoc loc;            /* location of the name */
} VarDecl;

typedef VEC(VarDecl *) VarDeclVec;

typedef enum StmtKind {
    STMT_BLOCK,            /* { ... } */
    STMT_DECL,             /* int a = 1, *p; */
    STMT_EXPR,             /* f(x); */
    STMT_IF,
    STMT_WHILE,
    STMT_DO_WHILE,
    STMT_FOR,
    STMT_BREAK,
    STMT_CONTINUE,
    STMT_RETURN,
    STMT_SWITCH,
    STMT_CASE,             /* case 1: stmt */
    STMT_DEFAULT,          /* default: stmt */
    STMT_EMPTY,            /* ; */
} StmtKind;

struct Stmt {
    StmtKind kind;
    SrcLoc loc;
    union {
        struct { StmtVec items; SrcLoc end_loc; } block;
        VarDeclVec decls;                                    /* STMT_DECL */
        Expr *expr;                                          /* STMT_EXPR */
        struct { Expr *cond; Stmt *then_stmt; Stmt *else_stmt; } if_;
        struct { Expr *cond; Stmt *body; } while_;           /* while and do-while */
        struct { Stmt *init; Expr *cond; Expr *step; Stmt *body; } for_;
        Expr *return_value;                                  /* STMT_RETURN, may be NULL */
        struct { Expr *cond; Stmt *body; } switch_;
        struct { Expr *value; Stmt *body; } case_;           /* case (value) / default (NULL) */
    };
};

/* ------------------------------------------------------------------------ */
/* Translation unit                                                         */
/* ------------------------------------------------------------------------ */

typedef struct FuncDef {
    const char *name;
    Type *type;            /* TY_FUNC: return type and parameters */
    Stmt *body;            /* STMT_BLOCK */
    bool is_static;
    SrcLoc loc;            /* location of the name */
    SrcLoc end_loc;        /* location of the closing brace */
} FuncDef;

typedef VEC(FuncDef *) FuncDefVec;

typedef enum GlobalKind {
    GLOBAL_FUNC,
    GLOBAL_VAR,
    GLOBAL_ENUM_CONST,
} GlobalKind;

/* Everything declared at file scope that a function body may refer to. */
typedef struct GlobalSymbol {
    GlobalKind kind;
    const char *name;
    Type *type;
    long long value;       /* GLOBAL_ENUM_CONST */
    SrcLoc loc;
} GlobalSymbol;

typedef struct TranslationUnit {
    const SourceFile *file;
    FuncDefVec funcs;
    VarDeclVec globals;
    StrMap symbols;        /* name -> GlobalSymbol* */
} TranslationUnit;

/* Constructors. */
Expr *expr_new(Arena *arena, ExprKind kind, SrcLoc loc);
Stmt *stmt_new(Arena *arena, StmtKind kind, SrcLoc loc);

/* Short names used by printers and diagnostics: "+", "&&", "++". */
const char *unary_op_name(UnaryOp op);
const char *binary_op_name(BinaryOp op);

#endif
