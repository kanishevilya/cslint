/* return-type: non-void functions that can end without a value. */
int sign(int x)
{
    if (x > 0)
        return 1;
    if (x < 0)
        return -1;
} // expect: return-type

int no_value(int x)
{
    if (x)
        return; // expect: return-type
    return 1;
}

/* Not reported. */
int always_returns(int x)
{
    if (x)
        return 1;
    else
        return 0;
}

int loops_forever(void)
{
    for (;;) { // expect: infinite-loop
    }
}

void procedure(void)
{
}

int main(void)
{
    return sign(1) + no_value(0) + always_returns(1);
}
