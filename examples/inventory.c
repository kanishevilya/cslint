/*
 * Example for the demo: a small inventory program with several typical
 * mistakes. Run:  ./build/cslint examples/inventory.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct item {
    char *name;
    int quantity;
    struct item *next;
} Item;

static Item *item_new(const char *name, int quantity)
{
    Item *item = malloc(sizeof *item);
    if (item == NULL)
        return NULL;
    item->name = strdup(name);
    if (item->name == NULL)
        return NULL;                       /* bug: item is leaked */
    item->quantity = quantity;
    item->next = NULL;
    return item;
}

static void list_free(Item *head)
{
    while (head != NULL) {
        Item *next = head->next;
        free(head->name);
        free(head);
        head = next;
    }
}

static int total_quantity(const Item *head)
{
    int total;                             /* bug: never initialized */
    for (const Item *it = head; it != NULL; it = it->next)
        total += it->quantity;
    return total;
}

static Item *load(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return NULL;

    Item *head = NULL;
    char name[64];
    int quantity;
    while (fscanf(f, "%63s %d", name, &quantity) == 2) {
        Item *item = item_new(name, quantity);
        if (item == NULL)
            return head;                   /* bug: f is not closed */
        item->next = head;
        head = item;
    }
    fclose(f);
    return head;
}

static int discount(int quantity)
{
    int percent = quantity * 2;            /* dead store: always overwritten */
    percent = quantity > 100 ? 10 : 0;
    return percent;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s FILE\n", argv[0]);
        return 2;
    }
    Item *items = load(argv[1]);
    char *report = malloc(64);
    if (report == NULL) {
        list_free(items);
        return 1;
    }
    int total = total_quantity(items);
    snprintf(report, 64, "total: %d, discount: %d%%", total, discount(total));
    list_free(items);
    free(report);
    puts(report);                          /* bug: use after free */
    return 0;
    printf("done\n");                      /* unreachable */
}
