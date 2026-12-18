/* Structs, unions, enums, typedefs and member access. */
#include <stddef.h>

struct point {
    int x, y;
};

typedef struct node {
    int value;
    struct node *next;
} Node;

typedef struct shape Shape;
struct shape {
    enum { CIRCLE, SQUARE = 4, TRIANGLE } kind;
    union {
        int radius;
        int side;
    };
    struct point center;
    unsigned visible : 1;
};

enum { LIMIT = 2 * 8 };

int structs(Node *head, Shape *shapes, size_t count)
{
    struct point origin = {0, 0};
    struct point corner = {.x = 1, .y = LIMIT};
    int total = origin.x + corner.y;
    for (Node *n = head; n != NULL; n = n->next)
        total += n->value;
    for (size_t i = 0; i < count; i++) {
        if (shapes[i].kind == CIRCLE)
            total += shapes[i].radius + shapes[i].center.x;
        else
            total += (&shapes[i])->side;
    }
    return total;
}
