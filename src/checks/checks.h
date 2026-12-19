#ifndef CSLINT_CHECKS_CHECKS_H
#define CSLINT_CHECKS_CHECKS_H

#include <stdbool.h>

#include "ir/ir.h"
#include "util/diag.h"

#define CHECK_LIST(X)                                                          \
    X(UNREACHABLE_CODE, "unreachable-code", true,                              \
      "code that can never be executed")                                       \
    X(RETURN_TYPE, "return-type", true,                                        \
      "non-void function that can end without returning a value")              \
    X(UNINITIALIZED, "uninitialized", true,                                    \
      "variable read before it is assigned on every path")                     \
    X(MAYBE_UNINITIALIZED, "maybe-uninitialized", true,                        \
      "variable read before it is assigned on some path")                      \
    X(DEAD_STORE, "dead-store", true,                                          \
      "value assigned to a variable is never read")                            \
    X(UNUSED_VARIABLE, "unused-variable", true,                                \
      "local variable that is never used")                                     \
    X(UNUSED_BUT_SET_VARIABLE, "unused-but-set-variable", true,                \
      "local variable that is assigned but never read")                        \
    X(UNUSED_PARAMETER, "unused-parameter", false,                             \
      "function parameter that is never used")                                 \
    X(CONSTANT_CONDITION, "constant-condition", true,                          \
      "condition of if/while/for that is always true or always false")         \
    X(INFINITE_LOOP, "infinite-loop", true,                                    \
      "loop with a constant true condition and no way out")                    \
    X(LEAK, "leak", true,                                                      \
      "memory or file that is not released on some path")                      \
    X(DOUBLE_FREE, "double-free", true,                                        \
      "memory or file released twice")                                         \
    X(USE_AFTER_FREE, "use-after-free", true,                                  \
      "pointer used after its memory was released")                            \
    X(MISMATCHED_DEALLOC, "mismatched-dealloc", true,                          \
      "resource released with the wrong function (free on a FILE*)")

typedef enum CheckId {
#define X(id, name, on, description) CHECK_##id,
    CHECK_LIST(X)
#undef X
    CHECK_COUNT
} CheckId;

typedef struct CheckInfo {
    CheckId id;
    const char *name;
    bool default_enabled;
    const char *description;
} CheckInfo;

const CheckInfo *check_info(CheckId id);
bool check_lookup(const char *name, CheckId *id_out);

typedef struct CheckConfig {
    bool enabled[CHECK_COUNT];
} CheckConfig;

void check_config_init(CheckConfig *config);
void check_config_enable_all(CheckConfig *config);

typedef struct AnalysisContext {
    const IrFunction *fn;
    const CheckConfig *config;
    DiagEngine *diags;
    Arena *arena;
    const bool *reachable;
} AnalysisContext;

Diagnostic *check_report(AnalysisContext *ctx, CheckId check, SrcLoc loc, const char *fmt, ...)
    CSLINT_PRINTF(4, 5);
void check_note(AnalysisContext *ctx, Diagnostic *diag, SrcLoc loc, const char *fmt, ...)
    CSLINT_PRINTF(4, 5);

bool *check_vars_read(const IrFunction *fn, Arena *arena);

void run_checks(const IrFunction *fn, const CheckConfig *config, DiagEngine *diags, Arena *arena);

void pass_reachability(AnalysisContext *ctx);
void pass_uninitialized(AnalysisContext *ctx);
void pass_liveness(AnalysisContext *ctx);
void pass_unused(AnalysisContext *ctx);
void pass_constant_conditions(AnalysisContext *ctx);
void pass_resources(AnalysisContext *ctx);

#endif
