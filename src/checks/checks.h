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
      "variable read before it is assigned on some path")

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

void run_checks(const IrFunction *fn, const CheckConfig *config, DiagEngine *diags, Arena *arena);

void pass_reachability(AnalysisContext *ctx);
void pass_uninitialized(AnalysisContext *ctx);

#endif
