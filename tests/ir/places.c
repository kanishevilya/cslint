/* Locals, parts of local aggregates and memory behind pointers. */
struct point { int x, y; };

int places(struct point *p, int i)
{
    int a[4] = {1, 2, 3, 4};
    struct point local;
    local.x = a[i];
    local.y = p->y;
    p[i].x = local.x + a[0];
    int *q = &local.y;
    return *q;
}
