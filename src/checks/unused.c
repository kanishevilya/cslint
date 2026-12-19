#include "checks/checks.h"

void pass_unused(AnalysisContext *ctx)
{
    const IrFunction *fn = ctx->fn;
    size_t nvars = fn->vars.len;
    if (nvars == 0)
        return;

    bool *read = check_vars_read(fn, ctx->arena);
    bool *written = ARENA_NEW_ARRAY(ctx->arena, bool, nvars);
    for (size_t b = 0; b < fn->blocks.len; b++) {
        const BasicBlock *block = fn->blocks.items[b];
        for (size_t i = 0; i < block->instrs.len; i++) {
            const IrInstr *instr = block->instrs.items[i];
            if (instr->dst >= 0 && instr->op != IR_DECL && !(instr->flags & IR_FLAG_DECL_INIT))
                written[instr->dst] = true;
        }
    }

    for (size_t v = 0; v < nvars; v++) {
        const IrVar *var = &fn->vars.items[v];
        if (read[v] || (var->flags & (VAR_TEMP | VAR_GLOBAL)))
            continue;
        if (var->flags & VAR_PARAM) {
            if (!written[v])
                check_report(ctx, CHECK_UNUSED_PARAMETER, var->loc, "unused parameter '%s'",
                             var->name);
        } else if (written[v]) {
            check_report(ctx, CHECK_UNUSED_BUT_SET_VARIABLE, var->loc,
                         "variable '%s' set but not used", var->name);
        } else {
            check_report(ctx, CHECK_UNUSED_VARIABLE, var->loc, "unused variable '%s'", var->name);
        }
    }
}
