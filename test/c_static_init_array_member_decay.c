/* fs/file.c's init_files: a global whose initialiser points into itself,
   `.coe = init_files.coe_init` an ARRAY member that decays to its address,
   baked in .data under -ffreestanding. */
#include <stdio.h>
struct fdt { unsigned max; unsigned long *coe; void **fd; };
struct files { int count; struct fdt *p; struct fdt fdtab; unsigned long coe_init[1]; void *fd_array[4]; };
struct files init_files = {
    .count = 1,
    .p = &init_files.fdtab,
    .fdtab = { .max = 4, .fd = &init_files.fd_array[0], .coe = init_files.coe_init },
};
int main(void)
{
    printf("%d %d %d %u\n", init_files.p == &init_files.fdtab,
           init_files.fdtab.coe == init_files.coe_init,
           init_files.fdtab.fd == &init_files.fd_array[0], init_files.fdtab.max);
    return 0;
}
