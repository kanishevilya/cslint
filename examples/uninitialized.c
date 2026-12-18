/*
 * Example: variables that are read before they get a value.
 */
#include <stdio.h>

int parse_sign(const char *s)
{
    int sign;
    if (s[0] == '-')
        sign = -1;
    else if (s[0] == '+')
        sign = 1;
    return sign;               /* not set when s starts with a digit */
}

int sum_positive(const int *values, int count)
{
    int total;
    for (int i = 0; i < count; i++) {
        if (values[i] > 0)
            total += values[i];  /* total was never initialized */
    }
    return total;
}

int main(void)
{
    int values[3] = {1, -2, 3};
    printf("%d %d\n", parse_sign("-5"), sum_positive(values, 3));
    return 0;
}
