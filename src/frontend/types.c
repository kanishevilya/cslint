#include "frontend/types.h"

#include <string.h>

Type *type_new(Arena *arena, TypeKind kind)
{
    Type *type = ARENA_NEW(arena, Type);
    type->kind = kind;
    type->array_len = -1;
    return type;
}

Type *type_pointer_to(Arena *arena, Type *base)
{
    Type *type = type_new(arena, TY_POINTER);
    type->base = base;
    return type;
}

Type *type_array_of(Arena *arena, Type *elem, long long len)
{
    Type *type = type_new(arena, TY_ARRAY);
    type->base = elem;
    type->array_len = len;
    return type;
}

Type *type_func_returning(Arena *arena, Type *ret)
{
    Type *type = type_new(arena, TY_FUNC);
    type->base = ret;
    return type;
}

Type *type_struct_of(Arena *arena, StructDef *sdef)
{
    Type *type = type_new(arena, TY_STRUCT);
    type->sdef = sdef;
    return type;
}

Type *type_clone(Arena *arena, const Type *type)
{
    Type *copy = ARENA_NEW(arena, Type);
    *copy = *type;
    return copy;
}

bool type_is_integer(const Type *type)
{
    if (type == NULL)
        return false;
    switch (type->kind) {
    case TY_BOOL: case TY_CHAR: case TY_SHORT: case TY_INT:
    case TY_LONG: case TY_LLONG: case TY_ENUM:
        return true;
    default:
        return false;
    }
}

bool type_is_arithmetic(const Type *type)
{
    return type_is_integer(type) ||
           (type != NULL && (type->kind == TY_FLOAT || type->kind == TY_DOUBLE));
}

bool type_is_pointer(const Type *type) { return type != NULL && type->kind == TY_POINTER; }
bool type_is_array(const Type *type) { return type != NULL && type->kind == TY_ARRAY; }
bool type_is_struct(const Type *type) { return type != NULL && type->kind == TY_STRUCT; }
bool type_is_void(const Type *type) { return type != NULL && type->kind == TY_VOID; }

bool type_is_aggregate(const Type *type)
{
    return type_is_array(type) || type_is_struct(type);
}

const Field *struct_find_field(const StructDef *sdef, const char *name)
{
    if (sdef == NULL)
        return NULL;
    for (size_t i = 0; i < sdef->fields.len; i++) {
        const Field *f = &sdef->fields.items[i];
        if (f->name != NULL && strcmp(f->name, name) == 0)
            return f;
        if (f->name == NULL && type_is_struct(f->type)) {
            const Field *inner = struct_find_field(f->type->sdef, name);
            if (inner != NULL)
                return inner;
        }
    }
    return NULL;
}

Type *type_field(const Type *struct_type, const char *field)
{
    if (!type_is_struct(struct_type))
        return NULL;
    const Field *f = struct_find_field(struct_type->sdef, field);
    return f ? f->type : NULL;
}

static const char *basic_name(const Type *type)
{
    switch (type->kind) {
    case TY_VOID:   return "void";
    case TY_BOOL:   return "_Bool";
    case TY_CHAR:   return type->is_unsigned ? "unsigned char" : "char";
    case TY_SHORT:  return type->is_unsigned ? "unsigned short" : "short";
    case TY_INT:    return type->is_unsigned ? "unsigned int" : "int";
    case TY_LONG:   return type->is_unsigned ? "unsigned long" : "long";
    case TY_LLONG:  return type->is_unsigned ? "unsigned long long" : "long long";
    case TY_FLOAT:  return "float";
    case TY_DOUBLE: return "double";
    case TY_ENUM:   return "enum";
    default:        return "?";
    }
}

const char *type_to_string(Arena *arena, const Type *type)
{
    if (type == NULL)
        return "<unknown>";
    if (type->name != NULL)
        return type->name;

    switch (type->kind) {
    case TY_POINTER:
        return arena_sprintf(arena, "%s *", type_to_string(arena, type->base));
    case TY_ARRAY:
        if (type->array_len >= 0)
            return arena_sprintf(arena, "%s [%lld]", type_to_string(arena, type->base),
                                 type->array_len);
        return arena_sprintf(arena, "%s []", type_to_string(arena, type->base));
    case TY_STRUCT:
        return arena_sprintf(arena, "%s %s", type->sdef && type->sdef->is_union ? "union" : "struct",
                             type->sdef && type->sdef->tag ? type->sdef->tag : "<anonymous>");
    case TY_FUNC: {
        const char *params = type->params.len == 0 && !type->is_variadic ? "void" : "";
        for (size_t i = 0; i < type->params.len; i++)
            params = arena_sprintf(arena, "%s%s%s", params, i ? ", " : "",
                                   type_to_string(arena, type->params.items[i].type));
        if (type->is_variadic)
            params = arena_sprintf(arena, "%s%s...", params, type->params.len ? ", " : "");
        return arena_sprintf(arena, "%s (%s)", type_to_string(arena, type->base), params);
    }
    case TY_UNKNOWN:
        return "<unknown>";
    default:
        return basic_name(type);
    }
}
