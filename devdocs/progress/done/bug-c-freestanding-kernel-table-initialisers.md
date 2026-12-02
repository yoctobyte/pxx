---
slug: bug-c-freestanding-kernel-table-initialisers
track: cfront
prio: 70
type: bug
status: done
owner: pxx2
created: 2026-12-02
closed: 2026-12-02
found-by: frank-user (claude-dupwt), GPU-driver census rerun10, freestanding-initialiser group
tags: [cfront, freestanding, initialiser, data, gpu-census, i915, freebsd, nouveau]
summary: "Five initialiser shapes a --freestanding object could not place in .data, so 18 GPU-driver/FreeBSD files stopped with 'its initialiser is not a constant' or 'an initialiser store into a member ... cannot be placed in .data'. Fixed in the baker (ir.inc): a constant-condition ?: of addresses (KOBJMETHOD), a struct member from a compound literal (i915 _MMIO), an address in a pointer-wide integer member (pciidlist), a floating constant into an integer member (nouveau fparams) and a bit builtin of a constant (REG_FIELD_PREP's __builtin_ffsll). intel_snps_phy.c then ran out of type aliases because every (T *) cast took a row; identical anonymous cast rows are now reused. 18/18 compile; test cfskt against gcc."
---

# Freestanding kernel-table initialisers

A `--freestanding` object has no start-up code, so every file-scope
initialiser must be baked into `.data` (CTryBakeGlobalInitBody). Anything
the baker does not fold is an error. The GPU-driver census rerun10 had 18
files in this group. The slug names one done ticket per shape; they share a
test and a commit, so they are recorded here together:

1. **bug-c-freestanding-constant-conditional-address-initialiser.** FreeBSD's
   `KOBJMETHOD(N, F)` is `{ &N_desc, (kobjop_t)(1 ? F : (N_t *)NULL) }`.
   CBakeIntValue already folded a constant-condition `?:`, but
   CBakeAddrValue did not. It now takes the chosen arm. Files: linux_pci,
   linux_i2c, linux_i2cbb, subr_bus, pci, vga_pci, iicbus, iicbb and
   Rainyday's pcib.
2. **bug-c-freestanding-struct-member-from-a-compound-literal.** i915's
   `#define _MMIO(r) ((const i915_reg_t){ .reg = (r) })` is in every register
   table. A record-typed store was refused outright. CBakeRecordFromLiteral
   places the literal's temp, bakes its chain, and then copies the bytes and
   any relocations inside it into the member (AN_DEFAULT zero-fills). Files:
   i915_cmd_parser, i915_ioctl, intel_dpll_mgr, intel_display_power_well,
   intel_guc_capture.
3. **bug-c-freestanding-address-in-an-integer-member.** i915's pciidlist has
   `.driver_data = (kernel_ulong_t)&i830_info`. An integer member as wide as
   a pointer now takes the same relocation as a pointer member. The
   condition is the same one the pointer path uses: x86-64, or
   --c-static-data.
4. **bug-c-freestanding-floating-constant-into-an-integer-member.**
   nouveau's tvmodesnv17.c has `{64.311690 * id5, ...}` in `int64_t`
   members. The new CBakeFloatValue folds literals, integer constants,
   unary minus, `+ - * /` and casts. The integer store truncates toward zero
   as C converts.
5. **bug-c-freestanding-bit-builtin-of-a-constant-initialiser.** i915's
   REG_FIELD_PREP shifts by `__builtin_ffsll(mask) - 1` (intel_audio's
   hdmi_audio_clock, intel_snps_phy's PHY tables). CBakeIntValue folds a
   call to cfront's `__pxx_builtin_{ffs,ctz,clz,popcount,parity}{32,64}` with
   a constant argument. clz/ctz of 0 stays unfolded, because gcc leaves it
   undefined.
6. **bug-c-every-pointer-cast-takes-a-type-alias-row.** With 5 fixed,
   intel_snps_phy.c stopped with "too many type aliases" (MAX_TYPEALIAS
   16384). Each `__is_constexpr` has two pointer casts, and every
   `(T *)e` registered a new anonymous alias row. Measured: 17000 lines of
   `sizeof((int *)8)` failed at line 16358. ParseCUnary now reuses an
   identical row from a 256-entry ring (CFindCastAlias). The ring only
   proposes candidates; every field is re-read from the table, so a
   recycled row is never matched. Nothing writes to a cast's row after it
   is registered.

## Test

`test/c_freestanding_kernel_tables.c` holds all five initialiser shapes. It is
compiled as a --freestanding object, linked by gcc with
`c_freestanding_kernel_tables_main.c` and compared with the same pair built
by gcc (row cfskt in test-core). The frozen dd10a212c2 compiler refuses the
file.

Census: all 18 rows of /data/tmp/nodisx-dupwt/dbg/rerun10.tsv in this group
now compile.
