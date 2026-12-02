/* SPDX-License-Identifier: Zlib */
/* Prints the tables of c_freestanding_kernel_tables.c (a --freestanding pxx
   object, or the same file compiled by gcc as the oracle). */
#include <stdio.h>
typedef struct { unsigned int reg; } reg_t;
struct dpll_regs { reg_t ctl, cfgcr1, cfgcr2; };
struct wl { reg_t offset; unsigned int size; const char *name; };
struct dev_info { int gen; };
struct pci_device_id { unsigned int vendor, device; unsigned long driver_data; };
struct fparam { long long k1, ki; int small; };
struct pll { int clock; unsigned int ref, cp; };
extern const struct dpll_regs fs_dpll[3];
extern const struct wl fs_white[2];
extern const reg_t fs_lone;
extern const struct pci_device_id fs_ids[3];
extern struct fparam fs_fparams[2];
extern struct pll fs_pll;
int fs_call_method(int i, int x);

int main(void)
{
    int i;
    printf("%d\n", fs_call_method(0, 5));
    for (i = 0; i < 3; i++)
        printf("%x %x %x\n", fs_dpll[i].ctl.reg, fs_dpll[i].cfgcr1.reg, fs_dpll[i].cfgcr2.reg);
    for (i = 0; i < 2; i++)
        printf("%x %u %s\n", fs_white[i].offset.reg, fs_white[i].size, fs_white[i].name);
    printf("%u\n", fs_lone.reg);
    for (i = 0; i < 2; i++)
        printf("%x %d\n", fs_ids[i].device, ((const struct dev_info *)fs_ids[i].driver_data)->gen);
    printf("%lu\n", fs_ids[2].driver_data);
    for (i = 0; i < 2; i++)
        printf("%lld %lld %d\n", fs_fparams[i].k1, fs_fparams[i].ki, fs_fparams[i].small);
    printf("%d %x %x\n", fs_pll.clock, fs_pll.ref, fs_pll.cp);
    return 0;
}
