/* An i386 C int or pointer parameter lives in its incoming argument slot
   (no copy into the frame), as gcc's does. It must still behave as a
   variable of its own: modified, address taken, read after a call that
   reuses the stack, next to wider and narrower parameters -- under plain
   cdecl and under -mregparm=3, called from gcc -m32
   (c_i386_a_parameter_lives_in_its_argument_slot_main.c). */

void bump(int *p);

int ps_modify(int a, int b)
{
    a += b;
    b = a * 2;
    return a + b;
}

int ps_address(int a)
{
    bump(&a);
    bump(&a);
    return a;
}

char *ps_ptr(char *s, int n)
{
    while (n-- > 0 && *s)
        s++;
    return s;
}

long long ps_mixed(char c, long long w, int i, short h, unsigned u)
{
    i -= c;
    u ^= (unsigned)h;
    return w + i + u;
}

int ps_recurse(int n, int acc)
{
    if (n == 0)
        return acc;
    return ps_recurse(n - 1, acc + n);
}
