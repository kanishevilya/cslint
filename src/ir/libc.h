#ifndef CSLINT_IR_LIBC_H
#define CSLINT_IR_LIBC_H

#include <stdbool.h>

typedef enum ResourceKind {
    RES_UNKNOWN,
    RES_MEMORY,
    RES_FILE,
} ResourceKind;

bool libc_is_noreturn(const char *name);

ResourceKind libc_allocates(const char *name);

ResourceKind libc_releases(const char *name);

bool libc_is_realloc(const char *name);

bool libc_borrows_args(const char *name);

bool libc_returns_first_arg(const char *name);

const char *libc_release_function(ResourceKind kind);

#endif
