#include "checks/checks.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ir/cfg.h"

static const CheckInfo check_table[CHECK_COUNT] = {
#define X(id, name, on, description) {CHECK_##id, name, on, description},
    CHECK_LIST(X)
#undef X
};

const CheckInfo *check_info(CheckId id)
{
    return &check_table[id];
}

bool check_lookup(const char *name, CheckId *id_out)
{
    for (int i = 0; i < CHECK_COUNT; i++) {
        if (strcmp(check_table[i].name, name) == 0) {
            *id_out = (CheckId)i;
            return true;
        }
    }
    return false;
}

void check_config_init(CheckConfig *config)
{
    for (int i = 0; i < CHECK_COUNT; i++)
        config->enabled[i] = check_table[i].default_enabled;
}

void check_config_enable_all(CheckConfig *config)
{
    for (int i = 0; i < CHECK_COUNT; i++)
        config->enabled[i] = true;
}

Diagnostic *check_report(AnalysisContext *ctx, CheckId check, SrcLoc loc, const char *fmt, ...)
{
    if (!ctx->config->enabled[check] || fmt == NULL)
        return NULL;
    char message[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(message, sizeof(message), fmt, ap);
    va_end(ap);
    return diag_emit(ctx->diags, ctx->fn->file, SEV_WARNING, loc, check_table[check].name, "%s",
                     message);
}

void check_note(AnalysisContext *ctx, Diagnostic *diag, SrcLoc loc, const char *fmt, ...)
{
    if (diag == NULL || fmt == NULL)
        return;
    char message[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(message, sizeof(message), fmt, ap);
    va_end(ap);
    diag_note(ctx->diags, diag, loc, "%s", message);
}

bool *check_vars_read(const IrFunction *fn, Arena *arena)
{
    bool *read = ARENA_NEW_ARRAY(arena, bool, fn->vars.len);
    for (size_t v = 0; v < fn->vars.len; v++)
        read[v] = (fn->vars.items[v].flags & VAR_ADDR_TAKEN) != 0;
    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        for (size_t i = 0; i < block->instrs.len; i++) {
            const IrInstr *instr = block->instrs.items[i];
            for (size_t u = 0; u < instr->use_count; u++)
                read[instr->uses[u]] = true;
        }
    }
    return read;
}

typedef struct Pass {
    const char *name;
    void (*run)(AnalysisContext *ctx);
    CheckId checks[4];
    size_t check_count;
} Pass;

static const Pass passes[] = {
    {"reachability", pass_reachability, {CHECK_UNREACHABLE_CODE, CHECK_RETURN_TYPE}, 2},
    {"uninitialized", pass_uninitialized, {CHECK_UNINITIALIZED, CHECK_MAYBE_UNINITIALIZED}, 2},
    {"liveness", pass_liveness, {CHECK_DEAD_STORE}, 1},
    {"unused", pass_unused,
     {CHECK_UNUSED_VARIABLE, CHECK_UNUSED_BUT_SET_VARIABLE, CHECK_UNUSED_PARAMETER}, 3},
    {"constant-conditions", pass_constant_conditions,
     {CHECK_CONSTANT_CONDITION, CHECK_INFINITE_LOOP}, 2},
    {"resources", pass_resources,
     {CHECK_LEAK, CHECK_DOUBLE_FREE, CHECK_USE_AFTER_FREE, CHECK_MISMATCHED_DEALLOC}, 4},
};

static bool pass_needed(const Pass *pass, const CheckConfig *config)
{
    for (size_t i = 0; i < pass->check_count; i++)
        if (config->enabled[pass->checks[i]])
            return true;
    return false;
}

void run_checks(const IrFunction *fn, const CheckConfig *config, DiagEngine *diags, Arena *arena)
{
    AnalysisContext ctx;
    ctx.fn = fn;
    ctx.config = config;
    ctx.diags = diags;
    ctx.arena = arena;
    ctx.reachable = cfg_reachable_blocks(fn, arena);

    for (size_t i = 0; i < ARRAY_LEN(passes); i++)
        if (pass_needed(&passes[i], config))
            passes[i].run(&ctx);
}
