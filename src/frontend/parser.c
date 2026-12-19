#include "frontend/parser.h"
#include "frontend/parser_internal.h"

#include <stdarg.h>
#include <stdio.h>

const Token *parser_peek(const Parser *p, size_t ahead)
{
    size_t index = p->pos + ahead;
    if (index >= p->count)
        index = p->count - 1;
    return &p->tokens[index];
}

const Token *parser_cur(const Parser *p)
{
    return parser_peek(p, 0);
}

bool parser_at(const Parser *p, TokenKind kind)
{
    return parser_cur(p)->kind == kind;
}

const Token *parser_advance(Parser *p)
{
    const Token *tok = parser_cur(p);
    if (tok->kind != TOK_EOF)
        p->pos++;
    return tok;
}

bool parser_accept(Parser *p, TokenKind kind)
{
    if (!parser_at(p, kind))
        return false;
    parser_advance(p);
    return true;
}

const Token *parser_expect(Parser *p, TokenKind kind, const char *context)
{
    const Token *tok = parser_cur(p);
    if (tok->kind != kind) {
        if (tok->kind == TOK_EOF)
            parser_error(p, tok->loc, "expected '%s' %s, but reached end of file",
                         token_kind_name(kind), context);
        parser_error(p, tok->loc, "expected '%s' %s, found '%.*s'", token_kind_name(kind),
                     context, (int)tok->length, tok->start);
    }
    return parser_advance(p);
}

const char *parser_token_text(Parser *p, const Token *tok)
{
    return arena_strndup(p->arena, tok->start, tok->length);
}

void parser_error(Parser *p, SrcLoc loc, const char *fmt, ...)
{
    char message[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(message, sizeof(message), fmt, ap);
    va_end(ap);
    const SourceFile *file = parser_cur(p)->file ? parser_cur(p)->file : p->file;
    diag_emit(p->diags, file, SEV_ERROR, loc, NULL, "%s", message);
    longjmp(p->bailout, 1);
}

static void add_builtin_typedef(Parser *p, const char *name, TypeKind kind, bool is_unsigned)
{
    Type *type = type_new(p->arena, kind);
    type->is_unsigned = is_unsigned;
    type->name = name;
    strmap_put(&p->typedefs, name, type);
}

static void register_builtin_typedefs(Parser *p)
{
    static const struct {
        const char *name;
        TypeKind kind;
        bool is_unsigned;
    } builtins[] = {
        {"size_t", TY_LONG, true},     {"ssize_t", TY_LONG, false},
        {"ptrdiff_t", TY_LONG, false}, {"intptr_t", TY_LONG, false},
        {"uintptr_t", TY_LONG, true},  {"off_t", TY_LONG, false},
        {"time_t", TY_LONG, false},    {"clock_t", TY_LONG, false},
        {"int8_t", TY_CHAR, false},    {"uint8_t", TY_CHAR, true},
        {"int16_t", TY_SHORT, false},  {"uint16_t", TY_SHORT, true},
        {"int32_t", TY_INT, false},    {"uint32_t", TY_INT, true},
        {"int64_t", TY_LLONG, false},  {"uint64_t", TY_LLONG, true},
        {"bool", TY_BOOL, false},      {"wchar_t", TY_INT, false},
    };
    for (size_t i = 0; i < ARRAY_LEN(builtins); i++)
        add_builtin_typedef(p, builtins[i].name, builtins[i].kind, builtins[i].is_unsigned);

    StructDef *file_def = ARENA_NEW(p->arena, StructDef);
    file_def->tag = "FILE";
    Type *file_type = type_struct_of(p->arena, file_def);
    file_type->name = "FILE";
    strmap_put(&p->typedefs, "FILE", file_type);
}

GlobalSymbol *parser_declare_global(Parser *p, GlobalKind kind, const char *name, Type *type,
                                    SrcLoc loc)
{
    GlobalSymbol *sym = ARENA_NEW(p->arena, GlobalSymbol);
    sym->kind = kind;
    sym->name = name;
    sym->type = type;
    sym->loc = loc;
    strmap_put(&p->unit->symbols, name, sym);
    return sym;
}

static void parse_function_definition(Parser *p, const DeclSpec *spec, const Declarator *d)
{
    FuncDef *fn = ARENA_NEW(p->arena, FuncDef);
    fn->name = d->name;
    fn->file = parser_cur(p)->file ? parser_cur(p)->file : p->file;
    fn->type = d->type;
    fn->is_static = spec->storage == STORAGE_STATIC;
    fn->loc = d->loc;
    parser_declare_global(p, GLOBAL_FUNC, fn->name, fn->type, fn->loc);
    fn->body = parse_block(p);
    fn->end_loc = fn->body->block.end_loc;
    vec_push(p->arena, &p->unit->funcs, fn);
}

static void parse_external_declaration(Parser *p)
{
    DeclSpec spec;
    parse_decl_specifiers(p, &spec);
    if (parser_accept(p, TOK_SEMI))
        return;

    Declarator d = parse_declarator(p, spec.type, DECLARATOR_NAMED);
    if (d.type->kind == TY_FUNC && parser_at(p, TOK_LBRACE)) {
        parse_function_definition(p, &spec, &d);
        return;
    }

    for (;;) {
        if (spec.storage == STORAGE_TYPEDEF) {
            Type *alias = type_clone(p->arena, d.type);
            alias->name = d.name;
            strmap_put(&p->typedefs, d.name, alias);
        } else if (d.type->kind == TY_FUNC) {
            parser_declare_global(p, GLOBAL_FUNC, d.name, d.type, d.loc);
        } else {
            VarDecl *var = ARENA_NEW(p->arena, VarDecl);
            var->name = d.name;
            var->type = d.type;
            var->storage = spec.storage;
            var->loc = d.loc;
            if (parser_accept(p, TOK_ASSIGN))
                var->init = parse_initializer(p);
            vec_push(p->arena, &p->unit->globals, var);
            parser_declare_global(p, GLOBAL_VAR, d.name, d.type, d.loc);
        }
        if (!parser_accept(p, TOK_COMMA))
            break;
        d = parse_declarator(p, spec.type, DECLARATOR_NAMED);
    }
    parser_expect(p, TOK_SEMI, "after top-level declaration");
}

TranslationUnit *parse_translation_unit(Arena *arena, const SourceFile *file,
                                        const TokenVec *tokens, DiagEngine *diags)
{
    Parser p = {0};
    p.arena = arena;
    p.file = file;
    p.diags = diags;
    p.tokens = tokens->items;
    p.count = tokens->len;
    strmap_init(&p.typedefs, arena);
    strmap_init(&p.struct_tags, arena);

    TranslationUnit *unit = ARENA_NEW(arena, TranslationUnit);
    unit->file = file;
    strmap_init(&unit->symbols, arena);
    p.unit = unit;

    register_builtin_typedefs(&p);

    if (setjmp(p.bailout) != 0)
        return NULL;

    while (!parser_at(&p, TOK_EOF)) {
        if (parser_accept(&p, TOK_SEMI))
            continue;
        parse_external_declaration(&p);
    }
    return unit;
}
