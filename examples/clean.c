/*
 * Example: a correct program. cslint reports nothing here.
 */
#include <stdio.h>
#include <stdlib.h>

struct node {
    int value;
    struct node *next;
};

static struct node *push(struct node *head, int value)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL)
        return head;
    n->value = value;
    n->next = head;
    return n;
}

static void free_list(struct node *head)
{
    while (head != NULL) {
        struct node *next = head->next;
        free(head);
        head = next;
    }
}

static int count_lines(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    int lines = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (c == '\n')
            lines++;
    }
    fclose(f);
    return lines;
}

int main(int argc, char **argv)
{
    struct node *list = NULL;
    for (int i = 0; i < 5; i++)
        list = push(list, i * i);

    int sum = 0;
    for (struct node *n = list; n != NULL; n = n->next)
        sum += n->value;
    free_list(list);

    int lines = argc > 1 ? count_lines(argv[1]) : 0;
    printf("sum=%d lines=%d\n", sum, lines);
    return 0;
}
