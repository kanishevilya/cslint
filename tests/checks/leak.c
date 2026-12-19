/* leak: memory and files that are not released on some path. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int early_return(int fail)
{
    char *buf = malloc(64);
    if (buf == NULL)
        return -1;
    if (fail)
        return 1; // expect: leak
    free(buf);
    return 0;
}

int file_not_closed(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    int c = fgetc(f);
    return c; // expect: leak
}

void maybe_freed(int c)
{
    char *p = malloc(8);
    if (c)
        free(p);
} // expect: leak

void ignored_result(void)
{
    calloc(4, 4); // expect: leak
}

int overwritten_pointer(void)
{
    char *p = malloc(10); // expect: dead-store
    p = malloc(20);
    free(p);
    return 0; // expect: leak
}

int alias_freed(void)
{
    char *p = malloc(10);
    char *q = p;
    free(q);
    return 0;
}

/* Not reported: ownership leaves the function. */
char *returned(size_t n)
{
    char *p = malloc(n);
    if (p != NULL)
        memset(p, 0, n);
    return p;
}

struct holder {
    char *data;
};

void stored_in_struct(struct holder *h)
{
    h->data = malloc(32);
}

void consume(char *p);

void passed_to_unknown_function(void)
{
    char *p = malloc(16);
    consume(p);
}

int checked_with_exit(void)
{
    FILE *f = fopen("data.txt", "r");
    if (f == NULL) {
        perror("fopen");
        exit(1);
    }
    fclose(f);
    return 0;
}

int assignment_in_condition(void)
{
    char *line;
    if ((line = malloc(128)) == NULL)
        return -1;
    free(line);
    return 0;
}

char *copy_string(const char *src)
{
    char *s = malloc(strlen(src) + 1);
    if (!s)
        return NULL;
    s = strcpy(s, src);
    return s;
}

int cleared(void)
{
    char *buf = malloc(16);
    if (!buf)
        return 1;
    char *same = memset(buf, 0, 16);
    free(same);
    return 0;
}
