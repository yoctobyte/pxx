/* SPDX-License-Identifier: Zlib */
/* Kernel driver tables a --freestanding object must place in .data (it has
   nothing to run start-up stores as code), shapes from the GPU-driver census:
   - FreeBSD KOBJMETHOD: `(kobjop_t)(1 ? F : (N_t *)NULL)` (pci_methods, ...)
     bug-c-freestanding-constant-conditional-address-initialiser
   - i915 _MMIO: a struct member from a compound literal (skl_dpll_regs, ...)
     bug-c-freestanding-struct-member-from-a-compound-literal
   - i915 pciidlist: `(kernel_ulong_t)&info` in an integer member
     bug-c-freestanding-address-in-an-integer-member
   - nouveau fparams: `64.311690 * id5` into an int64_t member
     bug-c-freestanding-floating-constant-into-an-integer-member
   - i915 REG_FIELD_PREP: `__builtin_ffsll(mask) - 1` as a shift count
     bug-c-freestanding-bit-builtin-of-a-constant-initialiser
   Printed by c_freestanding_kernel_tables_main.c; gcc is the oracle. */
typedef int (*kobjop_t)(void);
typedef int probe_t(int);
struct kobjop_desc { int id; };
struct kobj_method { const struct kobjop_desc *desc; kobjop_t func; };
#define KOBJMETHOD(NAME, FUNC) { &NAME##_desc, (kobjop_t) (1 ? FUNC : (NAME##_t *)0) }
const struct kobjop_desc probe_desc = { 7 };
static int my_probe(int x) { return x * 3; }
struct kobj_method fs_methods[] = { KOBJMETHOD(probe, my_probe), { 0, 0 } };
int fs_call_method(int i, int x) { return ((probe_t *)fs_methods[i].func)(x) + fs_methods[i].desc->id; }

typedef struct { unsigned int reg; } reg_t;
#define _MMIO(r) ((const reg_t){ .reg = (r) })
struct dpll_regs { reg_t ctl, cfgcr1, cfgcr2; };
const struct dpll_regs fs_dpll[3] = {
    { .ctl = _MMIO(0x46010) },
    { .ctl = _MMIO(0x46014), .cfgcr1 = _MMIO(0x6C040), .cfgcr2 = _MMIO(0x6C044) },
    { .cfgcr2 = _MMIO(9), .ctl = _MMIO(8) },
};
struct wl { reg_t offset; unsigned int size; const char *name; };
const struct wl fs_white[] = { { .offset = _MMIO(0x2358), .size = 8, .name = "ts" }, { _MMIO(1), 4, "x" } };
const reg_t fs_lone = _MMIO(77);

struct dev_info { int gen; };
const struct dev_info i830_info = { 2 }, skl_info = { 9 };
typedef unsigned long kernel_ulong_t;
struct pci_device_id { unsigned int vendor, device; kernel_ulong_t driver_data; };
const struct pci_device_id fs_ids[] = {
    { 0x8086, 0x3577, .driver_data = (kernel_ulong_t)(&i830_info) },
    { 0x8086, 0x1912, .driver_data = (kernel_ulong_t)&skl_info },
    { 0 },
};

#define id5 (1 << 5)
struct fparam { long long k1, ki; int small; } fs_fparams[2] = {
    { 64.311690 * id5, -39.516924 * id5, 2.9 },
    { -0.000001 * id5, 7.5 * 2 + 0.25, -2.9 },
};

typedef unsigned int u32;
#define __bf_shf(x) (__builtin_ffsll(x) - 1)
#define FIELD_PREP(m, v) ((u32)(((v) << __bf_shf(m)) & (m)))
struct pll { int clock; u32 ref, cp; } fs_pll = {
    .clock = 162000, .ref = FIELD_PREP(0x38000000U, 3), .cp = FIELD_PREP(0xF0U, 5) | __builtin_popcount(0xF0) | (__builtin_ctz(0x80) << 8),
};
