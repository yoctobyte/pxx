/* i386: the address of a variable plus a constant -- a field, an element at
   a constant index -- is one instruction, `lea eax, [ebp+off+k]` or
   `mov eax, sym+k`, also for an element of a field (`g.name[2]`). What
   must not change: an extern array of another
   object is still reached through its own symbol, and a pointer one past
   the end of a global stays one past it rather than binding to whatever
   global follows. An element inside an extern, or inside a weak definition
   the other object replaces, relocates against that symbol with the offset
   as the addend. A -fno-pic object linked with a gcc -m32 main
   (c_i386_a_symbol_address_plus_a_constant_is_one_instruction_main.c). */

struct pt { int x, y; short tag; char name[6]; };

extern int lp_shared[4];          /* defined by the gcc side */
int lp_before[3] = {1, 2, 3};
int lp_after = 99;
__attribute__((weak)) int lp_weak[4];   /* the gcc side's strong one wins */
struct pt lp_global = {5, 6, 7, "abc"};

int lp_fields(void)
{
    struct pt local;
    local.x = 10;
    local.y = 20;
    local.tag = 3;
    local.name[0] = 'q';
    local.name[5] = 0;
    lp_global.y += local.y;
    lp_global.name[2] = 'Z';
    return local.x + local.y + local.tag + local.name[0] + lp_global.y;
}

int lp_extern(void)
{
    lp_shared[0] = 11;
    lp_shared[3] = lp_shared[1] + 40;
    lp_weak[2] = 77;
    return lp_shared[0] + lp_shared[3];
}

int *lp_end(void)
{
    return &lp_before[3];          /* one past the end */
}

int lp_grid(void)
{
    int g[2][3];
    g[0][0] = 1;
    g[1][2] = 12;
    g[1][0] = 10;
    return g[0][0] + g[1][2] + g[1][0];
}
