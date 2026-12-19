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

ResourceKind libc_allocates(const char *name)
{
    static const char *const memory[] = {
        "malloc", "calloc", "realloc", "strdup", "strndup", "aligned_alloc",
    };
    static const char *const files[] = {"fopen", "fdopen", "freopen", "tmpfile"};
    if (name_in(name, memory, ARRAY_LEN(memory)))
        return RES_MEMORY;
    if (name_in(name, files, ARRAY_LEN(files)))
        return RES_FILE;
    return RES_UNKNOWN;
}

ResourceKind libc_releases(const char *name)
{
    if (name == NULL)
        return RES_UNKNOWN;
    if (strcmp(name, "free") == 0)
        return RES_MEMORY;
    if (strcmp(name, "fclose") == 0)
        return RES_FILE;
    return RES_UNKNOWN;
}

bool libc_is_realloc(const char *name)
{
    return name != NULL && strcmp(name, "realloc") == 0;
}

bool libc_borrows_args(const char *name)
{
    static const char *const borrowers[] = {
        "strlen", "strnlen", "strcmp", "strncmp", "strcpy", "strncpy", "strcat", "strncat",
        "strchr", "strrchr", "strstr", "strspn", "strcspn", "strpbrk", "strtok", "memcpy",
        "memmove", "memset", "memcmp", "memchr", "atoi", "atol", "atoll", "atof", "strtol",
        "strtoul", "strtoll", "strtoull", "strtod", "toupper", "tolower", "qsort", "bsearch",
        "printf", "fprintf", "sprintf", "snprintf", "vprintf", "vfprintf", "vsprintf",
        "vsnprintf", "scanf", "fscanf", "sscanf", "puts", "fputs", "fputc", "putc", "putchar",
        "perror",
        "fgets", "fgetc", "getc", "ungetc", "fread", "fwrite", "fseek", "ftell", "rewind",
        "feof", "ferror", "clearerr", "fflush", "fileno", "setvbuf", "setbuf", "getline",
    };
    return name_in(name, borrowers, ARRAY_LEN(borrowers));
}

bool libc_returns_first_arg(const char *name)
{
    static const char *const functions[] = {
        "strcpy", "strncpy", "strcat", "strncat", "memcpy", "memmove", "memset",
        "strchr", "strrchr", "strstr", "strpbrk", "memchr", "fgets",
    };
    return name_in(name, functions, ARRAY_LEN(functions));
}

const char *libc_release_function(ResourceKind kind)
{
    switch (kind) {
    case RES_MEMORY:  return "free";
    case RES_FILE:    return "fclose";
    case RES_UNKNOWN: return "the matching function";
    }
    return "?";
}
