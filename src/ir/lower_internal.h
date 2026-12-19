#ifndef CSLINT_IR_LOWER_INTERNAL_H
#define CSLINT_IR_LOWER_INTERNAL_H

#include "ir/ir.h"
#include "util/strmap.h"

typedef struct Scope {
    StrMap names;
    struct Scope *parent;
} Scope;

typedef enum JumpFrameKind {
    FRAME_LOOP,
    FRAME_SWITCH,
} JumpFrameKind;

typedef struct JumpFrame {
    JumpFrameKind kind;
    BasicBlock *break_target;
    BasicBlock *continue_target;
    bool has_exit;
    struct JumpFrame *parent;
} JumpFrame;

typedef struct SwitchState {
    SwitchCaseVec cases;
    BasicBlock *default_target;
    struct SwitchState *parent;
} SwitchState;

typedef struct Lowerer {
    Arena *arena;
    const TranslationUnit *unit;
    IrFunction *fn;
    BasicBlock *cur;
    Scope *scope;
    StrMap globals;
    JumpFrame *frames;
    SwitchState *switch_state;
} Lowerer;

BasicBlock *lw_new_block(Lowerer *lw, const char *label);
IrInstr *lw_emit(Lowerer *lw, IrOp op, SrcLoc loc);
void lw_jump(Lowerer *lw, BasicBlock *target, SrcLoc loc, unsigned flags);
IrInstr *lw_branch(Lowerer *lw, Operand cond, BasicBlock *if_true, BasicBlock *if_false, SrcLoc loc);
void lw_continue_in(Lowerer *lw, BasicBlock *block);
int lw_temp(Lowerer *lw, Type *type);

typedef enum NameKind {
    NAME_VAR,
    NAME_CONST,
} NameKind;

typedef struct NameInfo {
    NameKind kind;
    int var;
    long long value;
} NameInfo;

NameInfo lw_resolve(Lowerer *lw, const char *name);
bool lw_find_local(const Lowerer *lw, const char *name, int *var_out);
void lw_mark_loops_exit(Lowerer *lw);

Type *lw_expr_type(Lowerer *lw, const Expr *expr);

Operand lower_rvalue(Lowerer *lw, const Expr *expr);
void lower_effect(Lowerer *lw, const Expr *expr);
void lower_var_init(Lowerer *lw, int var, const Expr *init, SrcLoc loc);
void lower_cond(Lowerer *lw, const Expr *cond, BasicBlock *if_true, BasicBlock *if_false);

#endif
