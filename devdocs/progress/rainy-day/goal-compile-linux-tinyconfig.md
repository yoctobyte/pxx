# 🗼 Lighthouse — boot a Linux tinyconfig kernel built with PXX's C frontend

> **STANDING REFUTATION — read before repeating the common objection.**
> *"The kernel depends on far more tooling than we have."* **True but irrelevant, and
> already settled as strategic decision #1 below:** pxx is a `.o` producer inside the
> standard toolchain — `CC=pxx`, with the kernel's own Makefile, GNU `as` and
> `ld -T vmlinux.lds` untouched. Mixing gcc-built and pxx-built objects per TU is then a
> *bisection tool*, not a compromise. The kernel is also C-only, and objtool/ORC,
> retpoline, kCFI, SLS and stack protector are all config-off-able.
> The objection resurfaced again on 2026-08-18, which is why this banner exists.
>
> **The real wall is not tooling — it is one subsystem we do not have:** the GNU
> inline-asm constraint engine (`asm` is currently in the parser's *skip list*), plus a
> forced `always_inline` inliner required for **correctness** (asm `"i"` immediate
> constraints need const-propagation), where today there is no inliner at all.

- **Type:** goal (lighthouse / end-goal — NOT a sprint ticket)
- **Track:** C (C frontend) + A (backend/ELF/codegen where noted)
- **Status:** rainy-day
- **Opened:** 2026-07-18
- **Nature:** a fixed point on the horizon to steer by, not a task to schedule.
  Attempting it will avalanche into many concrete tickets; those are the work,
  this is the bearing. Do not "start" this ticket — sub-tickets get crafted
  when we get there.

## The goal

PXX (as `CC=pxx` in the standard kernel make toolchain) compiles an x86-64
**tinyconfig** Linux kernel — mitigations off, frame-pointer unwinder, GNU
`as`+`ld` doing assemble/link — and the resulting `vmlinux`/`bzImage` **boots
to init in qemu**. The kernel is the hairiest GNU-C corpus in existence; the
point is the same as the FPC lighthouse
(`goal-compile-fpc-compiler.md`): conformance proven at industrial scale, this
time on the C/GNU side.

## Strategic decisions (settled in the 2026-07-18 gap analysis)

These shape everything below; they are why the scope is bounded:

1. **Be a `.o` producer in the standard toolchain, not a whole-program
   compiler.** The kernel is thousands of separately-compiled TUs linked by
   GNU `ld` against `vmlinux.lds`. We do NOT reimplement that: emit object
   files (`--emit-obj` already exists), let the kernel's own Makefile, `as`,
   and `ld -T` do their jobs. Bonus: per-TU bisection — mix gcc-built and
   pxx-built `.o`s to isolate miscompiles.
2. **Emit `.s` text and let GNU `as` assemble (at least for this target).**
   Kernel inline-asm strings are full of assembler directives
   (`.pushsection .altinstructions`, `.popsection`, `.long`, macros). With a
   text-asm emission path, inline asm reduces to string paste + operand
   substitution + constraint-driven register choice — the directives are
   `as`'s problem, we never parse AT&T ourselves.
3. **Config the hardening away.** objtool/ORC, retpoline, kCFI, SLS, stack
   protector are all off-able (`CONFIG_UNWINDER_FRAME_POINTER=y`,
   `CONFIG_MITIGATIONS=n`, `CONFIG_STACKPROTECTOR=n`; kCFI is clang-only).
   A boot goal owes none of them.

## Where the C frontend stands (2026-07-18)

Strong ISO-C + light-GNU base, proven on userspace corpora:

- zlib 1.3.1 compiles, program OUTPUT byte-identical to the gcc-built oracle
  (`done/feature-c-corpus-zlib.md`); SQLite and Lua compile and run; csmith
  differential fuzzing live (Track T); c-conformance 195/0 across x86-64,
  i386, aarch64, arm32, riscv32.
- Working: designated initializers, compound literals, `_Generic` (full
  structural type descriptors), bitfields incl. packed layout, VLAs, alloca,
  varargs, function-pointer declarator zoo, GNU statement expressions
  `({...})`, `packed`/`aligned` attributes, `#pragma pack`,
  `__builtin_expect/clz/ctz/popcount/va_*`.
- Preprocessor: variadic macros, `__VA_ARGS__`, `##` paste with rescan,
  include search paths, LP64 predefines.

## The gap — everything the kernel needs that we lack

Ordered roughly easy → hard. Most items are legwork; one is a real subsystem.

### Preprocessor (each ~an afternoon)
- `__COUNTER__` — kernel headers won't preprocess without it
  (`BUILD_BUG_ON`, `__UNIQUE_ID`, lockdep).
- `#include_next` — kernel/compiler header wrapping.
- `_Pragma(...)` operator; `#pragma once`.
- `__VA_OPT__` — used in newer trees.

### Builtins (mostly trivial)
- `__builtin_offsetof`, `__builtin_unreachable`, `__builtin_choose_expr`,
  `__builtin_types_compatible_p`, `__builtin_memcpy/memset` intrinsics.
- `__builtin_constant_p` — subtle one: kernel relies on it folding to 1 for
  constants to pick immediate-operand asm variants. Conservative always-0
  compiles fine but takes slow paths — acceptable for boot.

### Language / semantics (legwork, days each)
- `typeof` / `__typeof__` — pervasive (`container_of`, `min/max`,
  `READ_ONCE`). Machinery mostly exists via `_Generic`'s type descriptors.
- Flexible array members (`type name[];` trailing member).
- Computed goto / labels-as-values (`&&label`, `goto *p`) — BPF interpreter,
  some fast paths; tinyconfig may dodge most of it.
- `_Atomic` — kernel uses its own asm-based atomics, so likely NOT needed
  for boot; noted for completeness.
- Full pointer-depth ≥ 2 element typing (`not-implemented.md` C-interop gap).
- **Forced inliner for `__attribute__((always_inline))`** — no heuristics,
  no cost model, mechanical call-site substitution. Required for
  *correctness*, not perf: asm-bearing inline helpers need their `"i"`
  immediate constraints const-propagated. (There is currently NO inliner —
  IR pipeline does zero optimization.)

### Attributes (mechanical once named sections exist)
- `__attribute__((section("...")))` — the kernel image IS section attributes
  (`__init`, initcalls, `__ksymtab`, `__ex_table`). Currently only
  `packed`/`aligned` are honored; everything else silently dropped
  (`cparser.inc` attribute skip).
- `weak`, `alias`, `used`, `noinline`, `cold`, `constructor`.

### Object emission / toolchain (Track A; legwork given decision #1)
- More relocation types in the ELF `.o` writer — currently only 4
  (`R_X86_64_PLT32/GLOB_DAT/RELATIVE`, `R_386_GLOB_DAT`); need
  `R_X86_64_64/PC32/32/32S` at minimum.
- Arbitrary named sections — `elfwriter.inc` hardcodes `.text/.data/.bss`.
- Weak/alias/local symbol binding in the symbol table.
- **`.s` text emission path** next to the binary emitter (decision #2) —
  mechanical but real work; also independently useful (debugging, other
  targets).

### THE wall — GNU inline asm constraint engine (weeks, the one subsystem)
`asm`/`__asm__` is currently in the parser's statement *skip list* — zero
support. The kernel is saturated with it. With decision #2 the AT&T/directive
part vanishes; what remains is the genuinely hard core:
- Constraint letters and modifiers: `"r"`, `"m"` (real address modes), `"i"`
  (needs const-prop / forced inlining), `"=&r"` early-clobber, matching
  constraints (`"0"`), `"+m"` read-write.
- Clobber lists incl. `"memory"` (a codegen barrier) and `"cc"`.
- Operand modifiers (`%b0`, `%w1`, `%z2`) and symbolic operand names.
- Integration with register assignment — the one place the kernel meets our
  codegen intimately.
- **`asm goto`** (jump labels / static keys / `__get_user`) — asm with
  branch targets into C labels, incl. the output-operands variant. Moderate
  once the constraint engine exists.

### Kernel codegen gates (bounded, Track A)
- `-mcmodel=kernel` — kernel lives at the top of the address space;
  sign-extended 32-bit addressing (`R_X86_64_32S`). Small if codegen is
  already RIP-relative.
- **Never emit SSE/x87 in kernel code** (`-mno-sse` equivalent) — kernel has
  no FP context. pxx does FP via SSE2; any helper/memcpy-style codegen
  touching XMM must be gated off.
- No red zone (`-mno-red-zone` equivalent) — interrupts trash it.
- `-ffreestanding` mindset: no libc/crtl assumptions, no magic startup.

### Explicitly out of scope (config'd away, per decision #3)
- objtool validation, ORC unwind tables, retpoline, kCFI, SLS, stack
  protector, kernel modules (`=y` everything), non-x86-64 arches, non-tiny
  configs, unpatched-mainline purity (patching the kernel a little is fine —
  tccboot patched 2.4 heavily and still counted).

## Acceptance ladder

1. **Preprocess**: one kernel TU survives `pxx -E` (preprocessor items).
2. **Compile one TU**: an allnoconfig/tinyconfig TU compiles to `.o`
   (typeof, builtins, attributes, sections, relocs).
3. **Link**: full tinyconfig build where pxx compiles a growing subset of
   TUs, gcc the rest — per-TU mix is the bisection tool, not a compromise.
4. **All TUs**: `CC=pxx` for every C file; `as`/`ld` untouched.
5. **Boot**: qemu + `earlyprintk=serial,ttyS0` reaches init. THE bar.

## Risk notes

- The listed features are not the tail — the tail is the thousand small
  divergences the kernel's macro soup will surface, same shape as the
  SQLite/csmith campaigns. The differential-fuzzing + agent-fleet loop that
  crushed those is the mitigation; it is proven.
- Debugging silent miscompiles pre-console is the nasty part: no stdout,
  triple faults. Tooling answer: qemu early serial, plus gcc/pxx per-TU
  bisection from ladder step 3.
- Velocity calibration: clang→kernel took ~a decade, but they insisted on
  zero kernel patches, all configs, all arches. tccboot booted a (patched)
  2.4 kernel in 2004 with far less compiler than we have. At our measured
  pace the honest estimate is **order 1–3 months of focused campaign**, not
  years.

## Relationship to other lighthouses

Sibling of `goal-compile-fpc-compiler.md` — same "conformance at industrial
scale" motive, C-side instead of Pascal-side. Several sub-goals here are
independently valuable regardless of the kernel: `.s` emission, more reloc
types, named sections, `typeof`, the preprocessor items, the forced inliner.

## 2026-12-26 (poke, then pxx2): where a replay of tinyconfig stands

poke replayed the C compile commands of seven's lx/t64 (Linux 6.18, x86-64
tinyconfig) with `-O2 -ffreestanding -mcmodel=kernel -mno-red-zone
-mgeneral-regs-only`. Of 58 sampled files 1 compiled; 48 stopped on a
static assert of `_cache_table_type`, which was the packed enum
(done/bug-c-packed-enum-is-4-bytes, fixed). With static asserts bypassed,
of 72 files:

- 48 on file-scope asm in a section other than .text: `.export_symbol` (44,
  EXPORT_SYMBOL: `.section ".export_symbol","a"`, a local label, `.asciz`,
  `.ascii`, `.balign 8`, `.quad sym`, `.previous`), `.initcall*` (PREL32:
  `.long fn - .`) and `.static_call.text` (code). The data shape is DONE
  for x86-64 objects (CFsaEmitData, test c_file_scope_asm_data_section):
  the block's bytes become one global named after its label, in that
  section, with `.quad sym` as R_X86_64_64. The initcalls' `.long sym - .`
  is DONE too (CDRPc32, an R_X86_64_PC32). Still OPEN: code in
  `.static_call.text`, and one section per block (gas merges same-named
  sections into one; the linker does the same with pxx's, so only the
  object differs).
- 18 on `rip` as a register in an asm template (`lea 0(%%rip), %0`,
  _THIS_IP_). Fixed: numeric `disp(%rip)` (c_asm_rip_relative_displacement).
- 4 on "expected ')'", not looked into.

Also from poke: an "i" asm operand that is a parameter of an always_inline
function read $0 silently. It is refused by name now
(done/bug-c-asm-immediate-operand-that-is-not-a-constant-reads-0). The
kernel's `asm("leaq %c1(%%rip), %0" : "=r"(p) : "i"(p))` (asm.h) and the
static_branch helpers need "i" of a symbol address and always_inline
inlining, both OPEN.

## 2026-12-26 (pxx2): the census

`tools/nodisx/linux/census.py BUILD PXX OUT` replays every C compile of a
finished gcc build (its `.*.o.cmd`) through pxx, -I/-D/-include kept, and
writes OUT/summary.txt (count, first error grouped, per file). On seven:
`seven -w -c 10 -- 'bash tools/nodisx/linux/.census-job.sh'` (writes
`$SEVEN_CACHE/lx/census1`). 511 C files in lx/t64.

- census 1 (master f1119579e3): 8 of 511. 387 stopped on asm.h's
  rip_rel_ptr ("i" of a parameter in an always_inline helper nobody calls).
- census 2 (2e06182a41: the refusal waits for DCE, PREL32 initcalls,
  "i"(&var), typeof(T [N])): 37 of 511. Then: 150 cmpxchgb with a 32-bit
  register (the other-size arms of `switch (sizeof(*p))`), 127 `.byte
  773b-771b` (ALTERNATIVE: sections inside a function's asm), 85 `%a[var]`
  (the !SMP per-CPU read), 9 __pxx_assert_fail in host tools, 3
  .static_call.text, 3 clear_page_orig as a constant, 2 IR_UNSUPPORTED.
- then: constant switches drop their dead arms while parsing
  (c_switch_constant_drops_dead_arms); `%a`/`%P`, `"i"(&(var))`
  (c_asm_immediate_address_of_global); inline asm writing other sections:
  ALTERNATIVE's .altinstructions/.altinstr_replacement with .skip padding
  and label differences, _ASM_EXTABLE's `.long (1b) - .`
  (c_asm_alternative_sections, CAsmEncodeSectioned).
- census 5 to 7 (2026-12-26/27): 59, 62, then 95 of 511.
- census 8 (7c8367bbe0's tree): 396 of 511 once `$1f` was deferred and
  pushq's trailing text read. Then 65 _static_cpu_has.
- census 9 (2026-12-27, the tree after 7c8367bbe0): 486 of 511.
  _static_cpu_has is a copy per constant argument
  (CRewriteAlwaysInlineImmediates), `.altinstr_aux` goes into the code,
  and a replacement's `jmp %l[t_no]` is a PC32 to the routine's label.
  The 25 left are one or two of a kind: rip_rel_ptr (2), a struct/scalar
  assignment (2), lcallw, ljmpl, emms, "bdS", "[sum]" constraints, popl
  with a 32-bit register, `ds` prefix, .pci_fixup_header, `int3_magic:`
  before a global label, types_compatible_p on typeof(&fn) against a
  written function-pointer type (3), a cleanup variable past a struct
  return, an ms_abi direct call, `$1f` in iret_to_self.
- after census 9 (local replays, not a census): emms, the fn-pointer
  types_compatible_p (3), lib/parser.c's array-typedef parameter,
  kernel/events/core.c, init/do_mounts.c, insb (lib/iomap.c), the `ds`
  prefix (2), mm/slab_common.c's typeof of a sub-array: 13 more files,
  about 499 of 511. Left: rip_rel_ptr (2), lcallw, ljmpl, popl, "bdS",
  "[sum]", .pci_fixup_header, int3_magic, cleanup past a struct return,
  ms_abi, `$1f`, intel/core.c's call through an undetermined type.
- then cpu/common.c (dead 32-bit asm after `return`, an integer sum on
  an address in a static initialiser), reboot.c (ljmpl *mem),
  csum-wrappers_64.c ("[sum]"), boot/video.c ("bdS"), boot/pm.c
  (lcallw *mem): about 504 of 511. NOTE: arch/x86/boot/ is 16-bit setup
  code (-m16); pxx compiles it as 64-bit code, which counts for goal 1
  only. A booting image keeps gcc's objects there until pxx has a code16
  mode.
- then intel/core.c (static_call through typeof(*(((struct T *)0)->m))),
  boot/startup/gdt_idt.c and map_kernel.c (rip_rel_ptr copies per address
  argument): about 507 of 511. Left: .pci_fixup_header (quirks.c),
  int3_magic (alternative.c), cleanup past a struct return (io_apic.c),
  ms_abi (the EFI kmsg_dump_desc), `$1f` in iret_to_self.
- then static_call.c (`pushq $1f` from a rip-relative lea): about 508.
  alternative.c is past int3_magic (a local .type @function label) and
  stops at a named label inside inline asm
  (feature-c-a-named-label-inside-inline-asm).
- then io_apic.c (a struct returned past a cleanup), quirks.c (`(~0)`
  in file-scope .pci_fixup_header data), ioremap.c (an ms_abi mark that
  a token splice had moved onto kmsg_dump_desc): about 510 of 511, with
  alternative.c's named label the one left.
- census 10 (2026-12-27): 496 of 511. Ten files crashed the pxx-built
  compiler (rc -11): an unbracketed `a and b = c and d` in my
  CBakeAddrValue integer-sum arm baked TIMER_ENTRY_STATIC with no
  relocation kind set (fixed 4f25f6a821; the FPC-built compiler gave
  wrong relocations there instead of crashing). init/version.c: the
  ELFNOTE struct (typeof("") member, aligned(sizeof(Elf32_Word)) in
  lowercased attribute text, a typeof(array) member leaking its dims to
  the declarator). Fixed; pxx writes each note as its own PROGBITS "WA"
  section aligned 8, where gcc writes one NOTE "A" section aligned 4.
  The bytes agree; check this when vmlinux's PT_NOTE is linked.
- census 11 (2026-12-27, master 4f25f6a821, pxx-built compiler): 509 of
  511. The two left are fixed by the next two commits: version.c (the
  ELFNOTE struct) and alternative.c (a named label in inline asm, and
  x86_nops[]'s `x86nops + 1 + 2` table). By local replay all 511 compile:
  GOAL 1 reached, pending census 12 to confirm. Remember the caveat
  above: arch/x86/boot is -m16 code compiled as 64-bit.
- Lesson: the census uses the pxx-built compiler, so replay with one
  (`make compiler/pascal26`) as well as the FPC seed. A layout-dependent
  crash shows only there; `--map` names the routine.

Known limits of CAsmEncodeSectioned: a replacement that names a symbol
(`call %c[new]`, alternative_call) is refused; `.org` and string
addresses (__bug_table's `%c0` of __FILE__) are refused; an entry whose
asm is never emitted (the statement dropped as unreachable) keeps a zero
PC32 slot -- the kernel would read it as pointing at the table itself.
  The last point is fixed: an unemitted asm's section data goes to
  .discard.pxx.deadasm (b997bc2c6a).

## Goal 2: boot, pxx objects mixed in (2026-12-27)

The boot config is t64b: tinyconfig + 64BIT, PRINTK, EARLY_PRINTK, TTY,
SERIAL_8250(_CONSOLE), BLK_DEV_INITRD, RD_GZIP, BINFMT_ELF,
BINFMT_SCRIPT, PROC_FS, SYSFS, DEVTMPFS (tinyconfig itself has no
console and no ELF loader). The gcc build boots in QEMU to "PXX-INIT:
hello from init". The job (untracked tools/nodisx/linux/.boot-pxx-job.sh,
on seven) does a census --keep of t64b, swaps the pxx objects into a
copy of the tree (gcc is kept for arch/x86/boot, vdso, realmode, scripts,
arch/x86/tools, usr), links bzImage and boots it. SKIP=file keeps gcc's
object for that file, to bisect a miscompile.

Each attempt stopped at the vmlinux.o link (objtool), in this order:
1. `rsp` defined in every object: a global register variable
   (current_stack_pointer) had storage. Fixed 13d223b065.
2. asm goto with outputs, rdpkru/wrpkru/endbr64 (16 census-b files).
   Fixed 7d31c99d65.
3. ".altinstructions size not a multiple of 14": asm sections were
   aligned like C globals. Fixed 471b5f0110 (alignment as asked, 1 by
   default).
4. "can't find orig reloc": an asm in an arm the optimiser folded
   (__access_ok) kept its entries. Fixed b997bc2c6a.
5. "special: can't find new instruction": every asm section was WA, so
   .altinstr_replacement was not code. Fixed bcb984364a (flags as asked).
6. "can't decode instruction at .data.__pxx_asmsec_N": a dead routine's
   asm sections, now AX. Fixed 791829b620.
7. "special: can't find new instruction" again: an empty replacement's
   placeholder byte was 00, and objtool's linear decode of the merged
   .altinstr_replacement went out of step. Fixed b78966db64 (a nop).
8. "unannotated intra-function call" at .text: the runtime head had code
   and no symbol. Fixed c33a270286 (an unused head is .discard.pxx.head);
   slub.o still had one, because a fini thunk lived in it, and that
   thunk came from a misparsed typedef (`size_t (size)`) plus a
   "destructor" word match. Fixed cdf3159406.
9. ".altinstr_replacement+0xc: unannotated intra-function call" in
   entry.o (gas's): pxx's .discard.annotate_insn was WA with entsize 0,
   gas's M with 8, so ld -r kept two and objtool read only gas's. Fixed
   ac0f305f9a (merge flags and entry size from the flag string).
   The nld on seven was also stale (zero padding between code input
   sections, "__pxx_longjmp(): can't find starting instruction" in a
   hand objtool run); the boot job now rebuilds nld from the checkout.
10. The same, from file-scope asm (early_printk.c's ASM_ANNOTATE: the
   CFsaEmitData path). Fixed in ac0f305f9a too. 6a657126b8 makes a
   const object in a named section A, as gcc does (.init.rodata was
   split in two), and the dead head non-allocated.

11. "__pxx_asmsec_N+0x0: unsupported call to non-function": the
   replacement `call write_ibpb` was `e8 00 00 00 00` in five objects. A
   dead static inline's asm entry, filled at the end of the unit, dropped
   every relocation within 8 bytes of it, and the call's 4-byte PC32 was
   one. Fixed 0de1710983. The same landing has the section comparison's
   fixes: `section(".bss..page_aligned"), aligned(4096)` gave alignment 16
   (the lexer read "aligned" in the section name), const named sections
   are A, a zero named .bss is NOBITS (e54218fa53, 5596c37279).

Two checks that find these without a boot (scripts in /data/tmp/testtmp/bs,
run on seven over census-b and t64b): seccmp.py lists every section name
whose type, flags, entry size or alignment differ between the pxx object
and gcc's; relscan.py lists replacement calls and jumps with no
relocation.

Check for a split section after a hand ld -r (any name listed twice
with different flags is a flags mismatch between pxx and gcc/gas):
`readelf -SW vmlinux.o | grep -v ' RELA \| GROUP '` and count names.

12. "x86_pmu_handle_irq+0x12: unannotated intra-function call": the
   frame-align stub's call to the body. The body has its own local FUNC
   symbol now (`<name>.pxx_body`). Fixed e8908a3109.
   A per-object objtool scan (objwarn.sh) then found 65 "sibling call"
   warnings: a jump whose relocation named a function symbol with an
   addend into its middle. Such a relocation names the code section now
   (f207c5b580).
13. objtool passed for the first time. modpost: "section mismatch ...
   hash_pointers_mode_parse (.text.hash_pointers_mode_parse) ->
   hash_pointers_mode (.init.data)": pxx ignored a function's section
   attribute (`__init`). Fixed 0714110924; pxx --link takes such
   sections too.
14. modpost again: memblock_alloc_node (.text) -> memblock_alloc_try_nid
   (.init.text). gcc inlines that `static inline` helper; pxx emits it,
   and a local helper only init code calls now goes to its callers'
   section (.ref.text when they mix .init.text and .ref.text). Fixed
   896321564d.
15. modpost passed. The vmlinux link: undefined p4d_free_pud_page and
   dax_dedupe_file_range_compare, calls gcc drops because their
   condition is constant (`i_flags & 0`, a static inline returning
   false). Fixed e5bc25c5d0.
16. The link again: mm/memory.c's try_to_free_pte and two more, under a
   local only ever assigned false. Fixed c5a1d771a4 (a local given one
   constant reads as it; a constant call with impure arguments).

A third check, without a boot: undefscan.sh (seven) lists, per swapped-in
object, the undefined symbols gcc's object of the same file lacks and
vmlinux does not define: the link failures to come. undeflocal.sh replays
the files it named with a given compiler. After 16, only
arch/x86/kernel/fpu/signal.o and alternative.o still listed some.
alternative.o's are linker-script symbols, and the link takes them.
17. The link: fpu/signal.o's fpregs_soft_get, under
   `!static_cpu_has(X86_FEATURE_FPU)`, constant for a required feature.
   Fixed f0bdc59446 (literal arithmetic, a constant `?:`, and
   __builtin_constant_p of a literal). Its convert_to_fxsr and
   convert_from_fxsr remain: `ia32_frame &= 0` on a parameter kills the
   branch holding the only `ia32_fxstate = true`, and the constant false
   then reaches the static callee __fpu_restore_sig through its parameter.
   That is gcc's flow-sensitive propagation plus inlining, which pxx does
   not have. The boot job keeps that one object gcc's (SKIP=, the file
   tools/nodisx/linux/.boot-skip.txt) until it does.
18. The link: alternative.o's int3_selftest_ip (a named inline-asm label
   lost when the BUG_ON template after it reset the label table) and
   __retpoline_sites and friends (calls to functions that do nothing
   without CONFIG_MITIGATION_RETPOLINE). Fixed 7dd58d9c2f. The undefined
   symbol scan then lists only fpu/signal.o, which the boot keeps gcc's.

Goal 1, confirmed on seven: the boot job's census pass compiles every
object of the tinyconfig ("compiled 660 of 660"; 659 objects in
census-b) with pxx. The 511 above counted C files of lx/t64 only.

Goal 2, the first boots. From 19 on, vmlinux links and bzImage boots
in QEMU; each attempt shows how far the console gets.
19. Through "Initmem setup", then a page fault writing the struct page
   of pfn 1 (vmemmap not mapped). Boot 20 kept the six mm/arch-mm
   objects gcc's and got past it, so the fault was in one of them.
20. Past memory init, past SLUB, then a NULL worker pool in
   workqueue_init_early: per_cpu() on UP casts to
   `__typeof_unqual__(*(&var)) *`, and typeof(*(&arr)) read the element.
   Fixed 2a569a4f22. Also landed in this round: a folded constant return
   is converted to the return type (feb80dad14; frank-user fixed the
   same miss for constant locals).
21. The vmemmap fault again, so it was independent. A one-job bisect
   (.boot-bisect.sh: census-b reused, one boot per candidate, only that
   one pxx's) named mm/sparse-vmemmap.o. Two real bugs found there on
   the way, neither of them the fault: _static_cpu_has's `testb $bit,
   %a[cap_byte]` relocated against this object's .bss instead of
   boot_cpu_data, and encoded as testl (fixed 52c1529f2a). The other
   five mm objects booted further and hit init_pwq's BUG_ON: struct
   pool_workqueue is aligned(1 << WORK_STRUCT_PWQ_SHIFT), an enum
   constant the lexer read as 0 (fixed 43623ec788).
22. The vmemmap fault still. Under gdb in QEMU (seven: qemu -S -gdb,
   hbreak in vmemmap_populate_hugepages): the loop took the set-PMD
   branch and stored nothing. The call to the empty __weak default
   vmemmap_set_pmd had been folded away (7dd58d9c2f's empty-body rule
   skipped weak declarations, not weak definitions); x86's init_64.c
   defines the real one. Fixed 01e97fcd08.
23. A NULL `.apicdrivers` entry in x86_64_probe_apic: `= { &apic_x }`,
   a scalar in braces, was stored as 0 (fixed c7f9dd56b4, which also
   ran the cleanup of a declaration in a for-init, scoped_guard's shape:
   mutex_unlock was never called).
24. memcpy in apply_alternatives: the packed struct alt_instr was 16
   bytes, not 14, because its anonymous union kept its own alignment
   (fixed 5e99673836).
25. A hang after "Write protecting": function sections came after
   _etext as orphans, the NX pass covered them, and the page-fault path
   looped. A freestanding object now names every cut `.text`
   (9f7a45ca24).
26. "Run /init" then error -22: strnlen_user was handed a kernel text
   address. mask_user_address's runtime_const_ptr is an asm inside a
   statement-expression operand of another asm, and the inner asm
   overwrote the outer one's operands (fixed 44373c322f). A goto out of
   a cleanup scope also skipped the cleanup (8f2991d0e8).
27. Past exec, then silence: kfifo picks its record mode from
   sizeof(*fifo->rectype), an `unsigned char (*)[0]`, which answered 1
   instead of 0, so the serial core used __kfifo_in_r (fixed
   b19980f862).
28. **"PXX-INIT: hello from init"** (2026-12-28, master b19980f862).
   Every C object of the tinyconfig is pxx's except arch/x86/boot (the
   real-mode setup, kept gcc's) and arch/x86/kernel/fpu/signal.o (the
   IPA gap above). Goal 2 is reached. Next: a config with a block
   device and a shell, and closing the fpu/signal.o gap.

### Boot 28, exactly (2026-12-28)

What booted, so it can be repeated and checked.

- Compiler: pxx at master b19980f862, built on seven by the job itself
  (`cp stable_linux_amd64/default/pinned compiler/pascal26 && make
  compiler/pascal26`).
- Kernel: Linux 6.18.0, unpatched, in $SEVEN_CACHE/lx/linux-6.18.
- Config: `make tinyconfig`, then `scripts/config -e 64BIT -e PRINTK
  -e EARLY_PRINTK -e TTY -e SERIAL_8250 -e SERIAL_8250_CONSOLE
  -e BLK_DEV_INITRD -e RD_GZIP -e BINFMT_ELF -e BINFMT_SCRIPT -e PROC_FS
  -e SYSFS -e DEVTMPFS`, then `make olddefconfig`. The resulting
  .config is linux-boot/boot28-config.txt.
- Objects by pxx: every kernel C file the census compiles (660 of 660
  compiled; 608 objects in the image differ from gcc's), each built by
  tools/nodisx/linux/census.py with the kernel's own flags.
- Objects still gcc's:
  - arch/x86/boot/ (the real-mode setup and the decompressor);
  - arch/x86/realmode/init.o;
  - arch/x86/entry/vdso/ (vma.o and extable.o are kernel code; the
    vDSO images are user code);
  - arch/x86/kernel/fpu/signal.o (the inlining gap, item 17);
  - the host tools under scripts/ and tools/ (they run on the build
    machine and are not part of the kernel).
- Assembly files (.S) were assembled by gcc's driver with GNU as 2.46.
- Linker: GNU ld 2.46 (binutils, Ubuntu), for vmlinux.o, vmlinux and
  the bzImage; objtool is the kernel's own.
- The /init: a static gcc-built program that writes "PXX-INIT: hello
  from init" and powers off, in a cpio initramfs.
- Run: `qemu-system-x86_64 -m 256 -nographic -no-reboot -kernel
  bzImage -initrd initramfs.gz -append "console=ttyS0
  earlyprintk=serial,ttyS0 panic=-1"`, QEMU 10.2.1, under TCG.
- Console: linux-boot/boot28-console.txt.

To repeat it: build the gcc tree as above into t64b (`make O=t64b
bzImage`). Run the census with pxx into census-b (`python3
tools/nodisx/linux/census.py t64b compiler/pascal26 census-b --keep`).
Copy t64b to t64bp, copy each census object over its gcc twin except
the ones listed above, run `make O=t64bp bzImage`, and boot it. On seven
these steps are tools/nodisx/linux/.boot-gcc-job.sh and
.boot-pxx-job.sh, untracked helpers:

    seven -w -c 8 -t 120m -- 'SKIP=$PWD/tools/nodisx/linux/.boot-skip.txt JOBS=8 bash tools/nodisx/linux/.boot-pxx-job.sh'

Not yet "compiled entirely by pxx": fpu/signal.o, realmode/init.o and
vdso/vma.o + extable.o are kernel C that gcc still compiles, and the
assembler and linker are binutils. The next goal is to close the
three, then the vDSO, then the disk and shell config.

## 2026-12-29: the config with a disk and a shell boots

The owner's next step after tinyconfig: a config with a disk and a shell.
Built with pxx objects for every kernel C file but three, it mounts ext2
from virtio and runs a busybox shell script to "PXX-SHELL: done" (boot
32). The fixes, the three files still gcc's and the logs are in
goal-linux-compiled-entirely-by-pxx.md.
