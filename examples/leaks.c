/*
 * Example: memory and file handles that are leaked, freed twice or used
 * after being released.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *read_line(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return NULL;

    char *line = malloc(256);
    if (line == NULL)
        return NULL;           /* f is not closed on this path */

    if (fgets(line, 256, f) == NULL) {
        fclose(f);
        return NULL;           /* line is leaked on this path */
    }
    fclose(f);
    return line;
}

int duplicate_and_free(const char *text)
{
    char *copy = malloc(strlen(text) + 1);
    if (!copy)
        return -1;
    strcpy(copy, text);
    free(copy);
    int first = copy[0];       /* use after free */
    free(copy);                /* double free */
    return first;
}

void close_wrong(void)
{
    FILE *log = fopen("log.txt", "w");
    if (log != NULL) {
        fputs("done\n", log);
        free(log);             /* FILE* must be closed with fclose */
    }
}

int main(void)
{
    char *line = read_line("input.txt");
    if (line != NULL)
        printf("%s", line);
    free(line);
    malloc(16);                /* result ignored: leaked immediately */
    return duplicate_and_free("abc");
}
