/*
 * Small helpers shared by every module.
 */
#ifndef CSLINT_UTIL_COMMON_H
#define CSLINT_UTIL_COMMON_H

#include <stdbool.h>
#include <stddef.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

#if defined(__GNUC__) || defined(__clang__)
#define CSLINT_NORETURN __attribute__((noreturn))
#define CSLINT_PRINTF(fmt_idx, args_idx) __attribute__((format(printf, fmt_idx, args_idx)))
#else
#define CSLINT_NORETURN
#define CSLINT_PRINTF(fmt_idx, args_idx)
#endif

/* Prints "cslint: fatal: <message>" and terminates the process.
 * Used only for unrecoverable situations such as running out of memory. */
CSLINT_NORETURN void fatal(const char *fmt, ...) CSLINT_PRINTF(1, 2);

#endif
