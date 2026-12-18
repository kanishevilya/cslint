/*
 * Example: code that never runs and values that are never used.
 */
#include <stdio.h>

static int clamp(int value, int low, int high)
{
    if (value < low)
        return low;
    else if (value > high)
        return high;
    else
        return value;
    printf("clamped\n");       /* unreachable */
}

int checksum(const char *text)
{
    int result = 0;
    int length = 0;            /* assigned but never read */
    int unused;
    for (int i = 0; text[i] != '\0'; i++) {
        result = result * 31 + text[i];
        length = i + 1;
    }
    if (0)
        printf("debug: %d\n", result);
    return clamp(result, 0, 1000000);
}

int sign(int x)
{
    if (x > 0)
        return 1;
    if (x < 0)
        return -1;
}                              /* no return when x == 0 */

int main(void)
{
    printf("%d %d\n", checksum("hello"), sign(5));
    return 0;
}
