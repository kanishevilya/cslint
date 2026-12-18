#include "frontend/ast.h"

typedef struct Dumper {
    FILE *out;
    Arena *arena;
} Dumper;

static void indent(const Dumper *d, int depth)
{
    for (int i = 0; i < depth; i++)
        fputs("  ", d->out);
}

static void dump_expr(const Dumper *d, const Expr *e, int depth, const char *label);
static void dump_stmt(const Dumper *d, const Stmt *s, int depth, const char *label);

static void open_line(const Dumper *d, int depth, const char *label)
{
    indent(d, depth);
    if (label != NULL)
        fprintf(d->out, "%s: ", label);
}

static void dump_expr(const Dumper *d, const Expr *e, int depth, const char *label)
{
    if (e == NULL)
        return;
    open_line(d, depth, label);
    switch (e->kind) {
    case EXPR_INT:
        fprintf(d->out, "Int %llu\n", e->int_value);
        break;
    case EXPR_FLOAT:
        fprintf(d->out, "Float %g\n", e->float_value);
        break;
    case EXPR_STRING:
        fprintf(d->out, "String %s\n", e->string);
        break;
    case EXPR_IDENT:
        fprintf(d->out, "Ident %s\n", e->name);
        break;
    case EXPR_UNARY:
        fprintf(d->out, "Unary %s\n", unary_op_name(e->unary.op));
        dump_expr(d, e->unary.operand, depth + 1, NULL);
        break;
    case EXPR_BINARY:
        fprintf(d->out, "Binary %s\n", binary_op_name(e->binary.op));
        dump_expr(d, e->binary.lhs, depth + 1, NULL);
        dump_expr(d, e->binary.rhs, depth + 1, NULL);
        break;
    case EXPR_ASSIGN:
        fprintf(d->out, "Assign %s=\n", e->assign.op == BINOP_NONE ? "" : binary_op_name(e->assign.op));
        dump_expr(d, e->assign.target, depth + 1, "target");
        dump_expr(d, e->assign.value, depth + 1, "value");
        break;
    case EXPR_TERNARY:
        fprintf(d->out, "Ternary\n");
        dump_expr(d, e->ternary.cond, depth + 1, "cond");
        dump_expr(d, e->ternary.then_expr, depth + 1, "then");
        dump_expr(d, e->ternary.else_expr, depth + 1, "else");
        break;
    case EXPR_CALL:
        fprintf(d->out, "Call (%zu args)\n", e->call.args.len);
        dump_expr(d, e->call.callee, depth + 1, "callee");
        for (size_t i = 0; i < e->call.args.len; i++)
            dump_expr(d, e->call.args.items[i], depth + 1, "arg");
        break;
    case EXPR_INDEX:
        fprintf(d->out, "Index\n");
        dump_expr(d, e->index.base, depth + 1, "base");
        dump_expr(d, e->index.index, depth + 1, "index");
        break;
    case EXPR_MEMBER:
        fprintf(d->out, "Member %s%s\n", e->member.arrow ? "->" : ".", e->member.field);
        dump_expr(d, e->member.base, depth + 1, NULL);
        break;
    case EXPR_CAST:
        fprintf(d->out, "Cast (%s)\n", type_to_string(d->arena, e->cast.type));
        dump_expr(d, e->cast.operand, depth + 1, NULL);
        break;
    case EXPR_SIZEOF_TYPE:
        fprintf(d->out, "Sizeof (%s)\n", type_to_string(d->arena, e->sizeof_type));
        break;
    case EXPR_SIZEOF_EXPR:
        fprintf(d->out, "Sizeof\n");
        dump_expr(d, e->sizeof_expr, depth + 1, NULL);
        break;
    case EXPR_COMMA:
        fprintf(d->out, "Comma\n");
        dump_expr(d, e->comma.lhs, depth + 1, NULL);
        dump_expr(d, e->comma.rhs, depth + 1, NULL);
        break;
    case EXPR_INIT_LIST:
        fprintf(d->out, "InitList (%zu)\n", e->elems.len);
        for (size_t i = 0; i < e->elems.len; i++)
            dump_expr(d, e->elems.items[i], depth + 1, NULL);
        break;
    }
}

static void dump_var_decl(const Dumper *d, const VarDecl *v, int depth)
{
    indent(d, depth);
    fprintf(d->out, "Var %s : %s%s @%d:%d\n", v->name, type_to_string(d->arena, v->type),
            v->storage == STORAGE_STATIC ? " (static)" : "", v->loc.line, v->loc.col);
    dump_expr(d, v->init, depth + 1, "init");
}

static void dump_stmt(const Dumper *d, const Stmt *s, int depth, const char *label)
{
    if (s == NULL)
        return;
    open_line(d, depth, label);
    switch (s->kind) {
    case STMT_BLOCK:
        fprintf(d->out, "Block @%d:%d\n", s->loc.line, s->loc.col);
        for (size_t i = 0; i < s->block.items.len; i++)
            dump_stmt(d, s->block.items.items[i], depth + 1, NULL);
        break;
    case STMT_DECL:
        fprintf(d->out, "Decl @%d:%d\n", s->loc.line, s->loc.col);
        for (size_t i = 0; i < s->decls.len; i++)
            dump_var_decl(d, s->decls.items[i], depth + 1);
        break;
    case STMT_EXPR:
        fprintf(d->out, "ExprStmt @%d:%d\n", s->loc.line, s->loc.col);
        dump_expr(d, s->expr, depth + 1, NULL);
        break;
    case STMT_IF:
        fprintf(d->out, "If @%d:%d\n", s->loc.line, s->loc.col);
        dump_expr(d, s->if_.cond, depth + 1, "cond");
        dump_stmt(d, s->if_.then_stmt, depth + 1, "then");
        dump_stmt(d, s->if_.else_stmt, depth + 1, "else");
        break;
    case STMT_WHILE:
    case STMT_DO_WHILE:
        fprintf(d->out, "%s @%d:%d\n", s->kind == STMT_WHILE ? "While" : "DoWhile",
                s->loc.line, s->loc.col);
        dump_expr(d, s->while_.cond, depth + 1, "cond");
        dump_stmt(d, s->while_.body, depth + 1, "body");
        break;
    case STMT_FOR:
        fprintf(d->out, "For @%d:%d\n", s->loc.line, s->loc.col);
        dump_stmt(d, s->for_.init, depth + 1, "init");
        dump_expr(d, s->for_.cond, depth + 1, "cond");
        dump_expr(d, s->for_.step, depth + 1, "step");
        dump_stmt(d, s->for_.body, depth + 1, "body");
        break;
    case STMT_BREAK:
        fprintf(d->out, "Break @%d:%d\n", s->loc.line, s->loc.col);
        break;
    case STMT_CONTINUE:
        fprintf(d->out, "Continue @%d:%d\n", s->loc.line, s->loc.col);
        break;
    case STMT_RETURN:
        fprintf(d->out, "Return @%d:%d\n", s->loc.line, s->loc.col);
        dump_expr(d, s->return_value, depth + 1, NULL);
        break;
    case STMT_SWITCH:
        fprintf(d->out, "Switch @%d:%d\n", s->loc.line, s->loc.col);
        dump_expr(d, s->switch_.cond, depth + 1, "cond");
        dump_stmt(d, s->switch_.body, depth + 1, "body");
        break;
    case STMT_CASE:
        fprintf(d->out, "Case @%d:%d\n", s->loc.line, s->loc.col);
        dump_expr(d, s->case_.value, depth + 1, "value");
        dump_stmt(d, s->case_.body, depth + 1, NULL);
        break;
    case STMT_DEFAULT:
        fprintf(d->out, "Default @%d:%d\n", s->loc.line, s->loc.col);
        dump_stmt(d, s->case_.body, depth + 1, NULL);
        break;
    case STMT_EMPTY:
        fprintf(d->out, "Empty\n");
        break;
    }
}

void ast_dump_unit(FILE *out, const TranslationUnit *unit, Arena *arena)
{
    Dumper d = {out, arena};
    for (size_t i = 0; i < unit->globals.len; i++) {
        fputs("Global ", out);
        dump_var_decl(&d, unit->globals.items[i], 0);
    }
    for (size_t i = 0; i < unit->funcs.len; i++) {
        const FuncDef *fn = unit->funcs.items[i];
        fprintf(out, "FuncDef %s : %s @%d:%d\n", fn->name, type_to_string(arena, fn->type),
                fn->loc.line, fn->loc.col);
        for (size_t k = 0; k < fn->type->params.len; k++) {
            const Param *param = &fn->type->params.items[k];
            fprintf(out, "  Param %s : %s\n", param->name ? param->name : "<unnamed>",
                    type_to_string(arena, param->type));
        }
        dump_stmt(&d, fn->body, 1, NULL);
    }
}
