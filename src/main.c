#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "checks/checks.h"
#include "frontend/lexer.h"
#include "frontend/parser.h"
#include "ir/cfg_dot.h"
#include "ir/lower.h"
#include "util/arena.h"
#include "util/diag.h"
#include "util/source.h"

#define CSLINT_VERSION "0.1.0"

typedef enum DumpMode {
    DUMP_NONE,
    DUMP_TOKENS,
    DUMP_AST,
    DUMP_IR,
} DumpMode;

typedef enum ColorMode {
    COLOR_AUTO,
    COLOR_ALWAYS,
    COLOR_NEVER,
} ColorMode;

#define MAX_INCLUDE_DIRS 64

typedef struct Options {
    DumpMode dump;
    const char *include_dirs[MAX_INCLUDE_DIRS];
    size_t include_dir_count;
    CheckConfig checks;
    ColorMode color;
    DiagFormat format;
    const char *dot_path;
    char **files;
    int file_count;
} Options;

static void print_usage(FILE *out)
{
    fprintf(out,
            "Usage: cslint [options] <file.c>...\n"
            "\n"
            "Options:\n"
            "  -I <dir>         also search <dir> for #include \"...\" headers\n"
            "  -W<check>        enable a check (see --list-checks)\n"
            "  -Wno-<check>     disable a check\n"
            "  -Wall            enable all checks, including those off by default\n"
            "  --list-checks    list all checks and exit\n"
            "  --color=WHEN     colorize output: auto (default), always, never\n"
            "  --format=brief   one line per warning, without source excerpts\n"
            "\n"
            "Debugging:\n"
            "  --dump=tokens    print the token stream and exit\n"
            "  --dump=ast       print the abstract syntax tree and exit\n"
            "  --dump=ir        print the intermediate representation and exit\n"
            "  --dot=FILE       write control flow graphs in Graphviz format ('-' = stdout)\n"
            "  -h, --help       show this help and exit\n"
            "  --version        show version and exit\n");
}

static void list_checks(void)
{
    printf("%-26s %-8s %s\n", "CHECK", "DEFAULT", "DESCRIPTION");
    for (int i = 0; i < CHECK_COUNT; i++) {
        const CheckInfo *info = check_info((CheckId)i);
        printf("%-26s %-8s %s\n", info->name, info->default_enabled ? "on" : "off",
               info->description);
    }
}

static bool parse_warning_flag(const char *arg, CheckConfig *config)
{
    const char *name = arg + 2;
    if (strcmp(name, "all") == 0) {
        check_config_enable_all(config);
        return true;
    }
    bool enable = strncmp(name, "no-", 3) != 0;
    if (!enable)
        name += 3;
    CheckId id;
    if (!check_lookup(name, &id))
        return false;
    config->enabled[id] = enable;
    return true;
}

static int parse_options(int argc, char **argv, Options *opts)
{
    memset(opts, 0, sizeof(*opts));
    opts->files = &argv[1];
    check_config_init(&opts->checks);

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout);
            return -1;
        } else if (strcmp(arg, "--version") == 0) {
            printf("cslint %s\n", CSLINT_VERSION);
            return -1;
        } else if (strncmp(arg, "-I", 2) == 0) {
            const char *dir = arg[2] != '\0' ? arg + 2 : (i + 1 < argc ? argv[++i] : NULL);
            if (dir == NULL || opts->include_dir_count == MAX_INCLUDE_DIRS) {
                fprintf(stderr, "cslint: bad or too many -I options\n");
                return 2;
            }
            opts->include_dirs[opts->include_dir_count++] = dir;
        } else if (strcmp(arg, "--list-checks") == 0) {
            list_checks();
            return -1;
        } else if (strncmp(arg, "-W", 2) == 0) {
            if (!parse_warning_flag(arg, &opts->checks)) {
                fprintf(stderr, "cslint: unknown check in '%s' (see --list-checks)\n", arg);
                return 2;
            }
        } else if (strcmp(arg, "--color=auto") == 0) {
            opts->color = COLOR_AUTO;
        } else if (strcmp(arg, "--color=always") == 0) {
            opts->color = COLOR_ALWAYS;
        } else if (strcmp(arg, "--color=never") == 0) {
            opts->color = COLOR_NEVER;
        } else if (strcmp(arg, "--format=brief") == 0) {
            opts->format = DIAG_FORMAT_BRIEF;
        } else if (strcmp(arg, "--format=full") == 0) {
            opts->format = DIAG_FORMAT_FULL;
        } else if (strcmp(arg, "--dump=tokens") == 0) {
            opts->dump = DUMP_TOKENS;
        } else if (strcmp(arg, "--dump=ast") == 0) {
            opts->dump = DUMP_AST;
        } else if (strcmp(arg, "--dump=ir") == 0) {
            opts->dump = DUMP_IR;
        } else if (strncmp(arg, "--dot=", 6) == 0 && arg[6] != '\0') {
            opts->dot_path = arg + 6;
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

typedef struct Run {
    const Options *opts;
    DiagEngine *diags;
    Arena *arena;
    FILE *dot;
    int dot_clusters;
} Run;

static bool process_file(Run *run, const char *path)
{
    const Options *opts = run->opts;
    DiagEngine *diags = run->diags;
    Arena *arena = run->arena;

    const char *error = NULL;
    SourceFile *file = source_load(arena, path, &error);
    if (file == NULL) {
        diag_emit(diags, NULL, SEV_ERROR, SRCLOC_NONE, NULL, "cannot read '%s': %s", path, error);
        return false;
    }

    TokenVec tokens = {0};
    LexOptions lex_options = {opts->include_dirs, opts->include_dir_count};
    if (!lex_file(arena, file, diags, &lex_options, &tokens))
        return false;

    if (opts->dump == DUMP_TOKENS) {
        dump_tokens(&tokens);
        return true;
    }

    TranslationUnit *unit = parse_translation_unit(arena, file, &tokens, diags);
    if (unit == NULL)
        return false;

    if (opts->dump == DUMP_AST) {
        ast_dump_unit(stdout, unit, arena);
        return true;
    }

    for (size_t i = 0; i < unit->funcs.len; i++) {
        const FuncDef *def = unit->funcs.items[i];
        if (def->file != file)
            continue;
        IrFunction *fn = lower_function(arena, unit, def);
        if (opts->dump == DUMP_IR)
            ir_print_function(stdout, fn);
        if (run->dot != NULL)
            cfg_write_dot_function(run->dot, fn, run->dot_clusters++, arena);
        if (opts->dump == DUMP_NONE)
            run_checks(fn, &opts->checks, diags, arena);
    }
    return true;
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
    diags.format = opts.format;
    diags.use_color = opts.color == COLOR_ALWAYS ||
                      (opts.color == COLOR_AUTO && isatty(fileno(stderr)));

    Run run = {&opts, &diags, &arena, NULL, 0};
    if (opts.dot_path != NULL) {
        run.dot = strcmp(opts.dot_path, "-") == 0 ? stdout : fopen(opts.dot_path, "w");
        if (run.dot == NULL) {
            fprintf(stderr, "cslint: cannot write '%s'\n", opts.dot_path);
            arena_destroy(&arena);
            return 2;
        }
        cfg_write_dot_begin(run.dot);
    }

    bool ok = true;
    for (int i = 0; i < opts.file_count; i++) {
        ok = process_file(&run, opts.files[i]) && ok;
        diag_flush(&diags, stderr);
    }

    if (run.dot != NULL) {
        cfg_write_dot_end(run.dot);
        if (run.dot != stdout)
            fclose(run.dot);
    }
    size_t warnings = diags.warning_count;
    arena_destroy(&arena);
    if (!ok)
        return 2;
    return warnings > 0 ? 1 : 0;
}
