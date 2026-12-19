/* Shadowed variables are distinct (x and x.2); a declaration inside a loop
 * starts a new lifetime on every iteration (decl). */
int scopes(int n)
{
    int x = 1;
    for (int i = 0; i < n; i++) {
        int x = i * 2;
        n -= x;
    }
    return x;
}
