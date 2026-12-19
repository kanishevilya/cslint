#include "frontend/parser_internal.h"

#include "frontend/const_eval.h"

static bool is_typedef_name(const Parser *p, const Token *tok)
{
    return tok->kind == TOK_IDENT && strmap_find_n(&p->typedefs, tok->start, tok->length, NULL);
}

bool parser_starts_type_name(const Parser *p)
{
    const Token *tok = parser_cur(p);
    switch (tok->kind) {
    case TOK_KW_VOID: case TOK_KW_BOOL: case TOK_KW_CHAR: case TOK_KW_SHORT:
    case TOK_KW_INT: case TOK_KW_LONG: case TOK_KW_FLOAT: case TOK_KW_DOUBLE:
    case TOK_KW_SIGNED: case TOK_KW_UNSIGNED: case TOK_KW_CONST: case TOK_KW_VOLATILE:
    case TOK_KW_RESTRICT: case TOK_KW_STRUCT: case TOK_KW_UNION: case TOK_KW_ENUM:
        return true;
    case TOK_IDENT:
        return is_typedef_name(p, tok);
    default:
        return false;
    }
}

bool parser_starts_declaration(const Parser *p)
{
    switch (parser_cur(p)->kind) {
    case TOK_KW_TYPEDEF: case TOK_KW_EXTERN: case TOK_KW_STATIC: case TOK_KW_AUTO:
    case TOK_KW_REGISTER: case TOK_KW_INLINE: case TOK_KW_NORETURN:
        return true;
    default:
        return parser_starts_type_name(p);
    }
}

typedef struct SpecCounts {
    int void_, bool_, char_, short_, int_, long_, float_, double_;
    int signed_, unsigned_;
} SpecCounts;

static bool counts_empty(const SpecCounts *c)
{
    return !(c->void_ || c->bool_ || c->char_ || c->short_ || c->int_ || c->long_ ||
             c->float_ || c->double_ || c->signed_ || c->unsigned_);
}

static Type *type_from_counts(Parser *p, const SpecCounts *c)
{
    TypeKind kind;
    if (c->void_)        kind = TY_VOID;
    else if (c->bool_)   kind = TY_BOOL;
    else if (c->char_)   kind = TY_CHAR;
    else if (c->short_)  kind = TY_SHORT;
    else if (c->float_)  kind = TY_FLOAT;
    else if (c->double_) kind = TY_DOUBLE;
    else if (c->long_ >= 2) kind = TY_LLONG;
    else if (c->long_ == 1) kind = TY_LONG;
    else                 kind = TY_INT;

    Type *type = type_new(p->arena, kind);
    type->is_unsigned = c->unsigned_ > 0;
    return type;
}

static void parse_struct_fields(Parser *p, StructDef *def)
{
    parser_expect(p, TOK_LBRACE, "to start the struct body");
    while (!parser_accept(p, TOK_RBRACE)) {
        DeclSpec spec;
        parse_decl_specifiers(p, &spec);
        if (parser_accept(p, TOK_SEMI)) {
            Field anonymous = {NULL, spec.type};
            vec_push(p->arena, &def->fields, anonymous);
            continue;
        }
        do {
            Declarator d = parse_declarator(p, spec.type, DECLARATOR_EITHER);
            if (parser_accept(p, TOK_COLON))
                parse_conditional_expr(p);
            Field field = {d.name, d.type};
            vec_push(p->arena, &def->fields, field);
        } while (parser_accept(p, TOK_COMMA));
        parser_expect(p, TOK_SEMI, "after struct field");
    }
    def->complete = true;
}

static Type *parse_struct_specifier(Parser *p)
{
    const Token *keyword = parser_advance(p);
    bool is_union = keyword->kind == TOK_KW_UNION;
    const char *tag = NULL;
    if (parser_at(p, TOK_IDENT))
        tag = parser_token_text(p, parser_advance(p));
    if (tag == NULL && !parser_at(p, TOK_LBRACE))
        parser_error(p, keyword->loc, "expected a tag name or '{' after '%s'",
                     token_kind_name(keyword->kind));

    StructDef *def = tag ? strmap_get(&p->struct_tags, tag) : NULL;
    bool defines_body = parser_at(p, TOK_LBRACE);
    if (def == NULL || (defines_body && def->complete)) {
        def = ARENA_NEW(p->arena, StructDef);
        def->tag = tag;
        def->is_union = is_union;
        if (tag != NULL)
            strmap_put(&p->struct_tags, tag, def);
    }
    if (defines_body)
        parse_struct_fields(p, def);
    return type_struct_of(p->arena, def);
}

static Type *parse_enum_specifier(Parser *p)
{
    const Token *keyword = parser_advance(p);
    bool has_tag = parser_accept(p, TOK_IDENT);
    if (!has_tag && !parser_at(p, TOK_LBRACE))
        parser_error(p, keyword->loc, "expected a tag name or '{' after 'enum'");

    Type *type = type_new(p->arena, TY_ENUM);
    if (!parser_accept(p, TOK_LBRACE))
        return type;

    long long next = 0;
    while (!parser_at(p, TOK_RBRACE)) {
        const Token *name = parser_expect(p, TOK_IDENT, "in enum body");
        if (parser_accept(p, TOK_ASSIGN)) {
            Expr *value = parse_conditional_expr(p);
            if (!const_eval_int(value, &p->unit->symbols, &next))
                parser_error(p, value->loc, "enum value is not an integer constant");
        }
        GlobalSymbol *sym = parser_declare_global(p, GLOBAL_ENUM_CONST,
                                                  parser_token_text(p, name), type, name->loc);
        sym->value = next++;
        if (!parser_accept(p, TOK_COMMA))
            break;
    }
    parser_expect(p, TOK_RBRACE, "to close the enum body");
    return type;
}

void parse_decl_specifiers(Parser *p, DeclSpec *spec)
{
    SpecCounts counts = {0};
    Type *named = NULL;
    bool is_const = false;

    spec->type = NULL;
    spec->storage = STORAGE_NONE;
    spec->loc = parser_cur(p)->loc;

    for (;;) {
        const Token *tok = parser_cur(p);
        switch (tok->kind) {
        case TOK_KW_TYPEDEF:  spec->storage = STORAGE_TYPEDEF; break;
        case TOK_KW_EXTERN:   spec->storage = STORAGE_EXTERN; break;
        case TOK_KW_STATIC:   spec->storage = STORAGE_STATIC; break;
        case TOK_KW_AUTO: case TOK_KW_REGISTER:
        case TOK_KW_INLINE: case TOK_KW_NORETURN:
        case TOK_KW_VOLATILE: case TOK_KW_RESTRICT:
            break;
        case TOK_KW_CONST:    is_const = true; break;
        case TOK_KW_VOID:     counts.void_++; break;
        case TOK_KW_BOOL:     counts.bool_++; break;
        case TOK_KW_CHAR:     counts.char_++; break;
        case TOK_KW_SHORT:    counts.short_++; break;
        case TOK_KW_INT:      counts.int_++; break;
        case TOK_KW_LONG:     counts.long_++; break;
        case TOK_KW_FLOAT:    counts.float_++; break;
        case TOK_KW_DOUBLE:   counts.double_++; break;
        case TOK_KW_SIGNED:   counts.signed_++; break;
        case TOK_KW_UNSIGNED: counts.unsigned_++; break;
        case TOK_KW_STRUCT: case TOK_KW_UNION:
            if (named != NULL || !counts_empty(&counts))
                parser_error(p, tok->loc, "conflicting type specifiers");
            named = parse_struct_specifier(p);
            continue;
        case TOK_KW_ENUM:
            if (named != NULL || !counts_empty(&counts))
                parser_error(p, tok->loc, "conflicting type specifiers");
            named = parse_enum_specifier(p);
            continue;
        case TOK_IDENT:
            if (named == NULL && counts_empty(&counts) && is_typedef_name(p, tok)) {
                void *value = NULL;
                strmap_find_n(&p->typedefs, tok->start, tok->length, &value);
                named = value;
                break;
            }
            goto done;
        default:
            goto done;
        }
        parser_advance(p);
    }

done:
    if (named != NULL && !counts_empty(&counts))
        parser_error(p, spec->loc, "conflicting type specifiers");
    if (named == NULL && counts_empty(&counts))
        parser_error(p, parser_cur(p)->loc, "expected a type");

    spec->type = named != NULL ? named : type_from_counts(p, &counts);
    if (is_const) {
        spec->type = type_clone(p->arena, spec->type);
        spec->type->is_const = true;
    }
}

typedef enum SuffixKind { SUFFIX_ARRAY, SUFFIX_FUNC } SuffixKind;

typedef struct Suffix {
    SuffixKind kind;
    long long array_len;
    ParamVec params;
    bool variadic;
} Suffix;

typedef VEC(Suffix) SuffixVec;

static Type *adjust_param_type(Parser *p, Type *type)
{
    if (type_is_array(type))
        return type_pointer_to(p->arena, type->base);
    if (type->kind == TY_FUNC)
        return type_pointer_to(p->arena, type);
    return type;
}

static void parse_param_list(Parser *p, Suffix *suffix)
{
    if (parser_accept(p, TOK_RPAREN))
        return;
    if (parser_at(p, TOK_KW_VOID) && parser_peek(p, 1)->kind == TOK_RPAREN) {
        parser_advance(p);
        parser_advance(p);
        return;
    }
    do {
        if (parser_accept(p, TOK_ELLIPSIS)) {
            suffix->variadic = true;
            break;
        }
        DeclSpec spec;
        parse_decl_specifiers(p, &spec);
        Declarator d = parse_declarator(p, spec.type, DECLARATOR_EITHER);
        Param param;
        param.name = d.name;
        param.type = adjust_param_type(p, d.type);
        param.loc = d.name ? d.loc : spec.loc;
        vec_push(p->arena, &suffix->params, param);
    } while (parser_accept(p, TOK_COMMA));
    parser_expect(p, TOK_RPAREN, "to close the parameter list");
}

static long long parse_array_length(Parser *p)
{
    if (parser_at(p, TOK_RBRACKET))
        return -1;
    Expr *size = parse_assignment_expr(p);
    long long value;
    return const_eval_int(size, &p->unit->symbols, &value) ? value : -1;
}

static Type *parse_suffixes(Parser *p, Type *type)
{
    SuffixVec suffixes = {0};
    for (;;) {
        Suffix suffix = {0};
        if (parser_accept(p, TOK_LBRACKET)) {
            suffix.kind = SUFFIX_ARRAY;
            suffix.array_len = parse_array_length(p);
            parser_expect(p, TOK_RBRACKET, "to close the array declarator");
        } else if (parser_accept(p, TOK_LPAREN)) {
            suffix.kind = SUFFIX_FUNC;
            parse_param_list(p, &suffix);
        } else {
            break;
        }
        vec_push(p->arena, &suffixes, suffix);
    }

    for (size_t i = suffixes.len; i-- > 0;) {
        Suffix *s = &suffixes.items[i];
        if (s->kind == SUFFIX_ARRAY) {
            type = type_array_of(p->arena, type, s->array_len);
        } else {
            type = type_func_returning(p->arena, type);
            type->params = s->params;
            type->is_variadic = s->variadic;
        }
    }
    return type;
}

static bool at_nested_declarator(const Parser *p)
{
    return parser_at(p, TOK_LPAREN) && parser_peek(p, 1)->kind == TOK_STAR;
}

Declarator parse_declarator(Parser *p, Type *base, DeclaratorMode mode)
{
    Declarator d = {0};
    d.loc = parser_cur(p)->loc;

    Type *type = base;
    while (parser_accept(p, TOK_STAR)) {
        type = type_pointer_to(p->arena, type);
        while (parser_at(p, TOK_KW_CONST) || parser_at(p, TOK_KW_VOLATILE) ||
               parser_at(p, TOK_KW_RESTRICT)) {
            if (parser_advance(p)->kind == TOK_KW_CONST)
                type->is_const = true;
        }
    }

    if (at_nested_declarator(p)) {
        parser_advance(p);
        size_t inner_start = p->pos;
        parse_declarator(p, type, mode);
        parser_expect(p, TOK_RPAREN, "to close the nested declarator");
        Type *outer = parse_suffixes(p, type);
        size_t resume = p->pos;

        p->pos = inner_start;
        Declarator inner = parse_declarator(p, outer, mode);
        p->pos = resume;
        return inner;
    }

    if (parser_at(p, TOK_IDENT) && mode != DECLARATOR_ABSTRACT) {
        const Token *name = parser_advance(p);
        d.name = parser_token_text(p, name);
        d.loc = name->loc;
    } else if (mode == DECLARATOR_NAMED) {
        parser_error(p, parser_cur(p)->loc, "expected identifier in declaration");
    }

    d.type = parse_suffixes(p, type);
    return d;
}

Type *parse_type_name(Parser *p)
{
    DeclSpec spec;
    parse_decl_specifiers(p, &spec);
    return parse_declarator(p, spec.type, DECLARATOR_ABSTRACT).type;
}

static void declare_typedef(Parser *p, const Declarator *d)
{
    Type *alias = type_clone(p->arena, d->type);
    alias->name = d->name;
    strmap_put(&p->typedefs, d->name, alias);
}

Stmt *parse_declaration_stmt(Parser *p)
{
    DeclSpec spec;
    parse_decl_specifiers(p, &spec);
    Stmt *s = stmt_new(p->arena, STMT_DECL, spec.loc);
    if (parser_accept(p, TOK_SEMI))
        return s;

    do {
        Declarator d = parse_declarator(p, spec.type, DECLARATOR_NAMED);
        if (spec.storage == STORAGE_TYPEDEF) {
            declare_typedef(p, &d);
            continue;
        }
        VarDecl *var = ARENA_NEW(p->arena, VarDecl);
        var->name = d.name;
        var->type = d.type;
        var->storage = spec.storage;
        var->loc = d.loc;
        if (parser_accept(p, TOK_ASSIGN))
            var->init = parse_initializer(p);
        vec_push(p->arena, &s->decls, var);
    } while (parser_accept(p, TOK_COMMA));

    parser_expect(p, TOK_SEMI, "after declaration");
    return s;
}
