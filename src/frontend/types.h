/*
 * C types of the supported subset.
 *
 * The analyzer does not type-check programs (a compiler already does that);
 * types are needed to understand declarations and to tell apart, e.g.,
 * indexing a local array (a[i]) from dereferencing a pointer (p[i]).
 */
#ifndef CSLINT_FRONTEND_TYPES_H
#define CSLINT_FRONTEND_TYPES_H

#include <stdbool.h>

#include "util/arena.h"
#include "util/source.h"
#include "util/vec.h"

typedef enum TypeKind {
    TY_VOID,
    TY_BOOL,
    TY_CHAR,
    TY_SHORT,
    TY_INT,
    TY_LONG,
    TY_LLONG,
    TY_FLOAT,
    TY_DOUBLE,
    TY_ENUM,
    TY_POINTER,
    TY_ARRAY,
    TY_STRUCT,     /* also used for unions, see StructDef.is_union */
    TY_FUNC,
    TY_UNKNOWN,    /* type of an expression we could not figure out */
} TypeKind;

typedef struct Type Type;

typedef struct Field {
    const char *name;
    Type *type;
} Field;

typedef VEC(Field) FieldVec;

typedef struct StructDef {
    const char *tag;       /* NULL for anonymous structs */
    bool is_union;
    bool complete;         /* false for forward declarations / opaque types */
    FieldVec fields;
} StructDef;

typedef struct Param {
    const char *name;      /* NULL in prototypes like int f(int); */
    Type *type;
    SrcLoc loc;
} Param;

typedef VEC(Param) ParamVec;

struct Type {
    TypeKind kind;
    bool is_unsigned;
    bool is_const;
    Type *base;            /* pointee, array element or function return type */
    long long array_len;   /* -1 when unknown: int a[]; */
    StructDef *sdef;       /* TY_STRUCT */
    ParamVec params;       /* TY_FUNC */
    bool is_variadic;      /* TY_FUNC: (int, ...) */
    const char *name;      /* typedef name, used only for printing */
};

Type *type_new(Arena *arena, TypeKind kind);
Type *type_pointer_to(Arena *arena, Type *base);
Type *type_array_of(Arena *arena, Type *elem, long long len);
Type *type_func_returning(Arena *arena, Type *ret);
Type *type_struct_of(Arena *arena, StructDef *sdef);
Type *type_clone(Arena *arena, const Type *type);

bool type_is_integer(const Type *type);
bool type_is_arithmetic(const Type *type);
bool type_is_pointer(const Type *type);
bool type_is_array(const Type *type);
bool type_is_struct(const Type *type);
bool type_is_aggregate(const Type *type);     /* array or struct */
bool type_is_void(const Type *type);

const Field *struct_find_field(const StructDef *sdef, const char *name);

/* Type of a field access, or NULL if the struct or field is unknown. */
Type *type_field(const Type *struct_type, const char *field);

/* "int *", "char [16]", "struct node *", "size_t". */
const char *type_to_string(Arena *arena, const Type *type);

#endif
