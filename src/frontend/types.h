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
    TY_STRUCT,
    TY_FUNC,
    TY_UNKNOWN,
} TypeKind;

typedef struct Type Type;

typedef struct Field {
    const char *name;
    Type *type;
} Field;

typedef VEC(Field) FieldVec;

typedef struct StructDef {
    const char *tag;
    bool is_union;
    bool complete;
    FieldVec fields;
} StructDef;

typedef struct Param {
    const char *name;
    Type *type;
    SrcLoc loc;
} Param;

typedef VEC(Param) ParamVec;

struct Type {
    TypeKind kind;
    bool is_unsigned;
    bool is_const;
    Type *base;
    long long array_len;
    StructDef *sdef;
    ParamVec params;
    bool is_variadic;
    const char *name;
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
bool type_is_aggregate(const Type *type);
bool type_is_void(const Type *type);

const Field *struct_find_field(const StructDef *sdef, const char *name);

Type *type_field(const Type *struct_type, const char *field);

const char *type_to_string(Arena *arena, const Type *type);

#endif
