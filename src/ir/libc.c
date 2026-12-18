#include "ir/libc.h"

#include <stddef.h>
#include <string.h>

#include "util/common.h"

static bool name_in(const char *name, const char *const *list, size_t count)
{
    if (name == NULL)
        return false;
    for (size_t i = 0; i < count; i++)
        if (strcmp(name, list[i]) == 0)
            return true;
    return false;
}

bool libc_is_noreturn(const char *name)
{
    static const char *const noreturn[] = {
        "exit", "_Exit", "_exit", "abort", "quick_exit", "longjmp", "__builtin_unreachable",
    };
    return name_in(name, noreturn, ARRAY_LEN(noreturn));
}
