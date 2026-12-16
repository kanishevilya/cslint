/*
 * cslint — entry point and command line interface.
 */
#include <stdio.h>
#include <string.h>

#include "frontend/lexer.h"
#include "util/arena.h"
#include "util/diag.h"
#include "util/source.h"

#define CSLINT_VERSION "0.1.0"

typedef enum DumpMode {
    DUMP_NONE,
    DUMP_TOKENS,
} DumpMode;

typedef struct Options {
    DumpMode dump;
    char **files;           /* input paths (reuses argv storage) */
    int file_count;
} Options;

static void print_usage(FILE *out)
{
    fprintf(out,
            "Usage: cslint [options] <file.c>...\n"
            "\n"
            "Options:\n"
            "  --dump=tokens    print the token stream and exit\n"
            "  -h, --help       show this help and exit\n"
            "  --version        show version and exit\n");
}

/* Returns 0 on success, 2 on a usage error, -1 if the program should exit 0. */
static int parse_options(int argc, char **argv, Options *opts)
{
    memset(opts, 0, sizeof(*opts));
    opts->files = &argv[1];

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout);
            return -1;
        } else if (strcmp(arg, "--version") == 0) {
            printf("cslint %s\n", CSLINT_VERSION);
            return -1;
        } else if (strcmp(arg, "--dump=tokens") == 0) {
            opts->dump = DUMP_TOKENS;
        } else if (arg[0] == '-' && arg[1] != '\0') {
            fprintf(stderr, "cslint: unknown option '%s'\n", arg);
            return 2;
        } else {
            opts->files[opts->file_count++] = argv[i];
        }
    }
    if (opts->file_count == 0) {
        print_usage(stderr);
        return 2;
    }
    return 0;
}

static void dump_tokens(const TokenVec *tokens)
{
    for (size_t i = 0; i < tokens->len; i++) {
        const Token *t = &tokens->items[i];
        printf("%4d:%-3d %-16s '%.*s'\n", t->loc.line, t->loc.col,
               token_kind_name(t->kind), (int)t->length, t->start);
    }
}

/* Processes one input file. Returns false if it could not be analyzed. */
static bool process_file(const Options *opts, const char *path, DiagEngine *diags, Arena *arena)
{
    const char *error = NULL;
    SourceFile *file = source_load(arena, path, &error);
    if (file == NULL) {
        diag_emit(diags, NULL, SEV_ERROR, SRCLOC_NONE, NULL, "cannot read '%s': %s", path, error);
        return false;
    }

    TokenVec tokens = {0};
    if (!lex_file(arena, file, diags, &tokens))
        return false;

    if (opts->dump == DUMP_TOKENS) {
        dump_tokens(&tokens);
        return true;
    }

    fprintf(stderr, "cslint: analysis is not implemented yet\n");
    return false;
}

int main(int argc, char **argv)
{
    Options opts;
    int status = parse_options(argc, argv, &opts);
    if (status != 0)
        return status < 0 ? 0 : status;

    Arena arena;
    arena_init(&arena, 0);
    DiagEngine diags;
    diag_init(&diags, &arena);

    bool ok = true;
    for (int i = 0; i < opts.file_count; i++) {
        ok = process_file(&opts, opts.files[i], &diags, &arena) && ok;
        diag_flush(&diags, stderr);
    }

    arena_destroy(&arena);
    return ok ? 0 : 2;
}
