/*
 * cslint — entry point and command line interface.
 */
#include <stdio.h>
#include <string.h>

#define CSLINT_VERSION "0.1.0"

static void print_usage(FILE *out)
{
    fprintf(out,
            "Usage: cslint [options] <file.c>...\n"
            "\n"
            "Options:\n"
            "  -h, --help       show this help and exit\n"
            "  --version        show version and exit\n");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        print_usage(stderr);
        return 2;
    }
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(stdout);
            return 0;
        }
        if (strcmp(argv[i], "--version") == 0) {
            printf("cslint %s\n", CSLINT_VERSION);
            return 0;
        }
    }
    fprintf(stderr, "cslint: analysis is not implemented yet\n");
    return 2;
}
