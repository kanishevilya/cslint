/* All supported statements. */
int statements(int n)
{
    int acc = 0;
    if (n < 0)
        return -1;
    else if (n == 0) {
        return 0;
    } else
        acc = 1;

    while (n > 10)
        n /= 2;

    do {
        acc += n;
    } while (--n > 0);

    for (int i = 0; i < 3; i++) {
        if (i == 1)
            continue;
        acc += i;
    }
    for (;;)
        break;

    switch (acc % 4) {
    case 0:
        acc++;
        /* fall through */
    case 1:
    case 2: {
        int tmp = acc;
        acc = tmp * 2;
        break;
    }
    default:
        ;
    }
    { ; }
    return acc;
}
