#ifndef CSLINT_IR_IR_H
#define CSLINT_IR_IR_H

#include <stdbool.h>
#include <stdio.h>

#include "frontend/ast.h"
#include "util/arena.h"
#include "util/source.h"
#include "util/vec.h"

typedef enum OperandKind {
    OPND_NONE,
    OPND_VAR,
    OPND_INT,
    OPND_FLOAT,
    OPND_STRING,
} OperandKind;

typedef struct Operand {
    OperandKind kind;
    int var;
    long long int_value;
    double float_value;
    const char *text;
} Operand;

typedef VEC(Operand) OperandVec;

Operand opnd_none(void);
Operand opnd_var(int var);
Operand opnd_int(long long value);
Operand opnd_symbolic_int(long long value, const char *text);
Operand opnd_float(double value);
Operand opnd_string(const char *text);
bool opnd_is_var(Operand op);

typedef enum VarFlags {
    VAR_PARAM      = 1 << 0,
    VAR_TEMP       = 1 << 1,
    VAR_GLOBAL     = 1 << 2,
    VAR_STATIC     = 1 << 3,
    VAR_ADDR_TAKEN = 1 << 4,
} VarFlags;

typedef struct IrVar {
    const char *name;
    const char *display;
    Type *type;
    SrcLoc loc;
    unsigned flags;
} IrVar;

typedef VEC(IrVar) IrVarVec;

typedef enum IrOp {
    IR_COPY,
    IR_UNARY,
    IR_BINARY,
    IR_CALL,
    IR_ADDR_OF,
    IR_LOAD,
    IR_STORE,
    IR_PTR_ADD,
    IR_AGG_LOAD,
    IR_AGG_STORE,
    IR_AGG_INIT,
    IR_DECL,
    IR_EVAL,
    IR_JUMP,
    IR_BRANCH,
    IR_SWITCH,
    IR_RETURN,
    IR_UNREACHABLE,
} IrOp;

typedef enum IrFlags {
    IR_FLAG_SYNTHETIC       = 1 << 0,
    IR_FLAG_DECL_INIT       = 1 << 1,
    IR_FLAG_CONST_INIT      = 1 << 2,
    IR_FLAG_IMPLICIT_RETURN = 1 << 3,
} IrFlags;

typedef struct BasicBlock BasicBlock;

typedef struct SwitchCase {
    long long value;
    bool value_known;
    BasicBlock *target;
} SwitchCase;

typedef VEC(SwitchCase) SwitchCaseVec;

typedef struct NullTest {
    int var;
    bool true_means_null;
} NullTest;

typedef struct IrInstr {
    IrOp op;
    int dst;
    Operand a;
    Operand b;
    OperandVec args;
    const char *callee;
    const char *path;
    UnaryOp unop;
    BinaryOp binop;
    SrcLoc loc;
    unsigned flags;

    BasicBlock *targets[2];
    SwitchCaseVec cases;
    BasicBlock *default_target;
    NullTest null_test;

    int *uses;
    size_t use_count;
} IrInstr;

typedef VEC(IrInstr *) IrInstrVec;
typedef VEC(BasicBlock *) BlockVec;

struct BasicBlock {
    int id;
    const char *label;
    IrInstrVec instrs;
    BlockVec succs;
    BlockVec preds;
    bool suppress_unreachable;
};

typedef enum ConstCondKind {
    CONST_COND_IF,
    CONST_COND_LOOP,
    CONST_COND_DO_WHILE,
} ConstCondKind;

typedef struct ConstCond {
    ConstCondKind kind;
    SrcLoc loc;
    bool value;
    bool loop_has_exit;
} ConstCond;

typedef VEC(ConstCond) ConstCondVec;

typedef struct IrFunction {
    const char *name;
    const FuncDef *def;
    const SourceFile *file;
    Type *return_type;
    IrVarVec vars;
    BlockVec blocks;
    BasicBlock *entry;
    BasicBlock *exit;
    ConstCondVec const_conds;
    int temp_counter;
} IrFunction;

IrFunction *ir_function_new(Arena *arena, const FuncDef *def, const SourceFile *file);
int ir_add_var(IrFunction *fn, Arena *arena, const char *name, Type *type, SrcLoc loc,
               unsigned flags);
int ir_new_temp(IrFunction *fn, Arena *arena, Type *type);
BasicBlock *ir_new_block(IrFunction *fn, Arena *arena, const char *label);
IrInstr *ir_append(Arena *arena, BasicBlock *block, IrOp op, SrcLoc loc);

void ir_compute_uses(IrFunction *fn, Arena *arena);

bool ir_is_terminator(IrOp op);
IrInstr *ir_terminator(const BasicBlock *block);

bool ir_defines_fully(const IrInstr *instr);

static inline IrVar *ir_var(const IrFunction *fn, int id)
{
    return &fn->vars.items[id];
}

const char *ir_op_name(IrOp op);
void ir_print_operand(FILE *out, const IrFunction *fn, Operand op);
void ir_print_instr(FILE *out, const IrFunction *fn, const IrInstr *instr);
void ir_print_function(FILE *out, const IrFunction *fn);

#endif
