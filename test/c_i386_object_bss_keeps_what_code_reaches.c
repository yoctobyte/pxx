/* A freestanding i386 object drops the .bss bytes nothing in it can reach
   (the runtime's fixed slots, padding, runtime globals DCE left unused).
   What its code does reach must stay, at distinct addresses: a function-local
   static with no symbol of its own, one reached at a constant offset into it,
   a file-scope static, and storage an initialiser points into. Linked with a
   gcc -m32 main (c_i386_object_bss_keeps_what_code_reaches_main.c). */

static char name_buf[6];
static int counter;
static int table[8];
int *const table_mid = &table[4];
int shared_total;

char *bss_name(int level)
{
    static char lvl[6];
    lvl[0] = 'i';
    lvl[1] = '0' + level;
    lvl[2] = '8';
    lvl[3] = '6';
    lvl[4] = 0;
    return lvl;
}

char *bss_name_tail(void)
{
    static char tail[8];
    char *p = &tail[3];
    p[0] = 'o';
    p[1] = 'k';
    p[2] = 0;
    return &tail[3];
}

int bss_count(void)
{
    static int calls;
    counter += 2;
    return ++calls * 100 + counter;
}

int bss_table(int i, int v)
{
    table[i] = v;
    table_mid[i - 4] += 1;
    shared_total += table[i];
    name_buf[i % 6] = (char)('a' + i);
    return table[i] + name_buf[i % 6];
}
