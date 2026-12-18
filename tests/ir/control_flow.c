/* if/while/for/do, break and continue, short-circuit conditions. */
int control_flow(int n, const char *s)
{
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (i % 2 == 0 && s != 0)
            continue;
        count++;
    }
    while (count > 100) {
        count /= 2;
        if (count == 7)
            break;
    }
    do {
        count--;
    } while (count > 50);
    return count;
}
