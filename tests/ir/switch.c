/* switch with fall-through and default. */
int classify(int c)
{
    int kind = 0;
    switch (c) {
    case 0:
        kind = 1;
    case 1:
        kind += 2;
        break;
    default:
        kind = -1;
    }
    return kind;
}
