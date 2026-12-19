/* use-after-free */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct node {
    int value;
    struct node *next;
};

int read_after_free(void)
{
    int *p = malloc(sizeof *p);
    if (!p)
        return 0;
    *p = 1;
    free(p);
    return *p; // expect: use-after-free
}

void member_after_free(void)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        return;
    free(n);
    n->value = 3; // expect: use-after-free
}

void passed_after_free(void)
{
    char *s = malloc(4);
    if (!s)
        return;
    free(s);
    printf("%zu\n", strlen(s)); // expect: use-after-free
}

int maybe_after_free(int c)
{
    char *s = malloc(4);
    if (!s)
        return 0;
    s[0] = 'a';
    if (c)
        free(s);
    int first = s[0]; // expect: use-after-free
    return first; // expect: leak
}

void file_after_close(void)
{
    FILE *f = fopen("log.txt", "a");
    if (!f)
        return;
    fclose(f);
    fputs("late\n", f); // expect: use-after-free
}

/* Not reported. */
void free_list(struct node *head)
{
    while (head != NULL) {
        struct node *next = head->next;
        free(head);
        head = next;
    }
}

int compare_after_free(void)
{
    char *p = malloc(4);
    free(p);
    p = NULL;
    return p == NULL;
}
