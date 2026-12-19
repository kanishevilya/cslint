#include "checks/checks.h"

static void check_fact(AnalysisContext *ctx, const ConstCond *fact)
{
    switch (fact->kind) {
    case CONST_COND_IF:
        check_report(ctx, CHECK_CONSTANT_CONDITION, fact->loc, "condition is always %s",
                     fact->value ? "true" : "false");
        break;
    case CONST_COND_LOOP:
        if (!fact->value)
            check_report(ctx, CHECK_CONSTANT_CONDITION, fact->loc,
                         "loop condition is always false: the body never runs");
        else if (!fact->loop_has_exit)
            check_report(ctx, CHECK_INFINITE_LOOP, fact->loc,
                         "infinite loop: the condition is always true and the loop has no "
                         "break, return or exit");
        break;
    case CONST_COND_DO_WHILE:
        if (fact->value && !fact->loop_has_exit)
            check_report(ctx, CHECK_INFINITE_LOOP, fact->loc,
                         "infinite loop: the condition is always true and the loop has no "
                         "break, return or exit");
        break;
    }
}

void pass_constant_conditions(AnalysisContext *ctx)
{
    const ConstCondVec *facts = &ctx->fn->const_conds;
    for (size_t i = 0; i < facts->len; i++)
        check_fact(ctx, &facts->items[i]);
}
