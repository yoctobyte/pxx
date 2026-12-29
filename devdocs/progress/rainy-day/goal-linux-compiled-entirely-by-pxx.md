# Goal: Linux compiled entirely by pxx

Status: open (2026-12-28). Follows goal 2 of
goal-compile-linux-tinyconfig.md, which booted to init with pxx objects
for all kernel C except the four listed below (boot 28).

## What is left

Kernel C that boot 28 still took from gcc:

1. arch/x86/realmode/init.o, vdso/vma.o and vdso/extable.o. pxx already
   compiles them (census-b); the boot job kept them gcc's by directory
   prefix only. Boot 29 tries them with pxx.
2. arch/x86/kernel/fpu/signal.o. Its pxx object references
   convert_to_fxsr and convert_from_fxsr, which exist only with
   CONFIG_X86_32 or CONFIG_IA32_EMULATION, so the link fails.

Then, not kernel C but on the way to "entirely":

3. The vDSO images (vclock_gettime, vgetcpu, vgetrandom): user-space code
   built with its own flags and linked into vdso64.so.
4. arch/x86/boot/: 16-bit real-mode setup (-m16) and the decompressor.
5. The assembler (.S files) and the linker: binutils today. pxx has its
   own linker in tools/nodisx/ld; the boot job builds it and does not
   use it yet.

## fpu/signal.o: what gcc does that pxx does not

    bool fpu__restore_sig(void __user *buf, int ia32_frame)
    {
        bool ia32_fxstate = false;
        ...
        ia32_frame &= (IS_ENABLED(CONFIG_X86_32) || IS_ENABLED(CONFIG_IA32_EMULATION));
        if (ia32_frame && use_fxsr()) { ...; ia32_fxstate = true; }
        ...
        success = __fpu_restore_sig(buf, buf_fx, ia32_fxstate);
    }

and the static __fpu_restore_sig, defined earlier in the file, takes the
convert_from_fxsr path only when its ia32_fxstate parameter is true.
gcc sees three things:

- after `ia32_frame &= 0` the parameter is 0, so the `if` is dead;
- with that branch gone, ia32_fxstate is only ever false;
- __fpu_restore_sig has one caller, which passes the constant false, so
  inlined (or with that parameter propagated) its fxsr branch is dead.

copy_fpstate_to_sigframe has the same `ia32_fxstate &= 0` shape for
save_fsave_header.

pxx has CFoldConstLocals (a local every assignment of which stores one
constant). It lacks:

- a variable that is constant after a kill at the top level of the
  body, `x &= 0` or `x = 0` with no read before it and no label before
  it;
- ignoring writes in a branch that folded dead, then folding again;
- a constant parameter of a static function every call of which passes
  that constant. pxx compiles each body as it is parsed, so this needs
  the body of a static function deferred to the end of the unit
  (re-parsed from its tokens once every call is known), the smallest
  piece of gcc's unit-at-a-time. Address-taken functions are out.

The third is the large one. It also changes code for many other static
functions, so it wants its own gate on corpus code, not only the
kernel.

## State at the pause (2026-12-28, about 11:40)

Landed: 1f8ad3fc4e (the `&= 0` kill fold, ASTLogical, dead-arm writes)
and fa3fac3bf1 (deferred static bodies with constant parameters). With
them fpu/signal.o's undefined symbols match gcc's (20). Boot 29 booted
with realmode/init.o, vdso/vma.o and vdso/extable.o from pxx.

**REGRESSION, open, first thing to do:** boot 30 (master fa3fac3bf1+,
no object kept gcc's) fails to link: lib/vsprintf.o and others reference
an undefined `isdigit`. Reproduce locally:
`cd /data/tmp/testtmp/lx && PXX=<seed> ./one.sh lib/.vsprintf.o.cmd`,
then `nm one.o | grep -w isdigit` shows `U isdigit` (boot 29's compiler
did not). CAUSE FOUND: not the folds. Since 163fcd8cac (C library
builtins) `__has_builtin(__builtin_isdigit)` is 1, so Linux's ctype.h
uses `#define isdigit(c) __builtin_isdigit(c)` instead of its static
inline, and pxx lowers __builtin_isdigit to a call of the library
isdigit, which a freestanding kernel does not have. Fix: expand the
ctype builtins inline (`(unsigned)(c - '0') < 10` and friends), at least
under -ffreestanding, or report them absent there. Told frank-user.

Next after that: the disk + shell config built by pxx
(tools/nodisx/linux/.boot-disk-job.sh STAGE=pxx, untracked; the gcc
reference boots to "PXX-SHELL: done").

## Boot 31 (2026-12-28, 1fb39efecf): every kernel C object is pxx's

With the ctype fix (1fb39efecf) the isdigit regression is gone, and
boot 31 printed "PXX-INIT: hello from init" with no SKIP list:
fpu/signal.o, realmode/init.o, vdso/vma.o and vdso/extable.o are all
pxx's. Items 1 and 2 above are done. Left: the 16-bit setup and
realmode/rm, the vDSO images, the assembler and the linker (3 to 5).

## Boot 32 (2026-12-29, 91aec3c831): the disk config boots to a shell

The config with a disk and a shell (tinyconfig plus BLOCK, PCI,
VIRTIO_PCI/BLK, EXT2, MULTIUSER, FUTEX, POSIX_TIMERS and others;
linux-boot/boot32-disk-config.txt) built with pxx objects for 720 of the
kernel's C files mounts ext2 from virtio, runs a busybox /init script,
reads and writes the disk, and prints "PXX-SHELL: done"
(linux-boot/boot32-disk-console.txt). The gcc build of the same config
boots the same way.

What it took, each found with the prefix bisect (.boot-bisect-disk.sh)
and, for bio.o, gdb on QEMU:

- isdigit and the other ctype builtins in a freestanding object are
  bodies of their own (8f91866726; 163fcd8cac had made them library calls
  that do not exist in a kernel).
- A static stub returning NULL folds the tests of its result
  (e668e5dbc6: drivers/pci/remove.c's of_device_unregister did not
  link), and its calls keep their pointee type (b9d446daae).
- A global in a named section keeps its struct type's alignment
  (a9b2ada147) and fxrstorq is the 64-bit form (823f39ab7d): fpu/core.o's
  misaligned init_fpstate made fxrstor #GP until the stack overflowed.
- A pointer passed for a transparent union is the pointer (ccf227da08:
  fs/splice.o's release_pages(pages + keep, n)).
- A kernel's .bss cuts are named `.bss` (ec315aee7a, 91aec3c831): ld put
  each `.bss.<name>` orphan past __end_of_kernel_reserve, and the page
  allocator handed that memory out. block/bio.c's fs_bio_set took the
  ext2 superblock read; the oops was in mempool_free. The earlier NULL
  kmem_cache oops (xas_alloc) was the same.

Still gcc's in this boot, besides the directories kept by prefix (boot,
realmode/rm, the vDSO images):

1. block/blk-merge.c: "inline asm output operand has a side effect".
2. drivers/block/virtio_blk.c: "_Generic: no matching association and no
   default".
3. drivers/tty/serial/8250/8250_pci.c: "C global blacklist: its
   initialiser is not a constant this compiler can place in .data".

The census tool now removes an object before compiling it: a failed
compile had left the last run's object behind, and three bisects booted
a stale fs/splice.o.

## Boot 33 (2026-12-29, 29e7b4287a): every kernel C file of the disk config

With 29e7b4287a (typeof keeps `long long`, `&"text"` is a constant
address, an x86-64 "+m" output is evaluated once) blk-merge.c,
virtio_blk.c and 8250_pci.c compile too: the census compiles 774 of 774,
and the kernel built from them boots to "PXX-SHELL: done"
(linux-boot/boot33-disk-console.txt). Still gcc's, as in boot 31: the
directories kept by prefix (arch/x86/boot, realmode/rm, the vDSO images;
scripts/, arch/x86/tools/ and usr/ are host tools), the assembler and
the linker.

## Boot 34 (2026-12-29, be7ef798f3): the vDSO's C is pxx's too

vclock_gettime.c, vgetcpu.c and vgetrandom.c (the vDSO's C, built -fPIC
into vdso64.so) compile with pxx as they are: every relocation is PC32,
and vdso2c takes the image. The disk image now carries a static check
(tools/nodisx/linux/.vdsocheck.c, untracked) that compares the vDSO's
clock_gettime for four clocks, gettimeofday, time and getcpu with the raw
syscalls. Under QEMU without a TSC reference the clocksource is jiffies
and the vDSO only takes its syscall fallback, so the check boots with
`tsc_early_khz=2000000 tsc=reliable` (clocksource tsc): the vDSO reads
the TSC and computes the time itself. gcc's and pxx's kernels both print
"PXX-VDSO: ok" and "PXX-SHELL: done"
(linux-boot/boot34-disk-vdso-console.txt).

Left: arch/x86/boot (16-bit setup, the decompressor), realmode/rm, the
32-bit vDSO (vdso32, not in this config's use), the assembler and the
linker.

## Boot 35 (2026-12-29, 06fe793514): the decompressor's C is pxx's

arch/x86/boot/compressed's eight C files (misc, string, cmdline, error,
cpuflags, ident_map_64, idt_64, pgtable_64) compile with pxx's new -fPIE:
an external function's address is a GOTPCRELX load that ld relaxes to a
lea, so the -pie link keeps no run-time relocation (it asserts there is
none). misc.c includes voffset.h, which make writes from the vmlinux
being wrapped; the job compiles misc.c with pxx in the pxx tree after
the first make and links again (gcc's misc.o would otherwise come back).
The kernel with every kernel C object, the vDSO's C and the
decompressor's C from pxx boots to "PXX-SHELL: done" with "PXX-VDSO: ok"
(linux-boot/boot35-disk-decompressor-console.txt).

Left: the 16-bit setup (arch/x86/boot/*.c, -m16), realmode/rm, vdso32,
the assembler and the linker.

## Boot 36 (2026-12-29): every link by pxx's linker

The boot 35 kernel (all kernel C, the vDSO's and the decompressor's by
pxx) relinked with tools/nodisx/ld compiled by pxx, for all 23 links of
the build: vmlinux.o, vmlinux, the vDSO (-shared), realmode.elf,
setup.elf and the decompressor (-pie). An `ld` first in PATH answers
--version from GNU ld, so the configuration stays, and sends the
kernel's links to nld (host programs, objtool and scripts/, keep GNU
ld). vdso-image-64.c and misc.c, made again from the new vmlinux, are
compiled by pxx afterwards. PXX-SHELL: done, PXX-VDSO: ok
(linux-boot/boot36-disk-pxx-ld-console.txt).

The first try oopsed on 0xcccc...: nld put the ~10,000 `.data.<name>`
orphan sections after the last writable output section, which in
vmlinux.lds is inside the init region, so the kernel freed and poisoned
live data after boot (init 6676K, GNU's 908K). nld now places orphans as
GNU ld does: after .text, .rodata, .data or .bss, in input order.

Job: tools/nodisx/linux/.boot-ld-job.sh (untracked), on the t64dp tree
of the boot 35 run:

    seven -w -c 8 -t 60m -- 'JOBS=8 bash tools/nodisx/linux/.boot-ld-job.sh'

## Boot 37 (2026-12-29): pxx's assembler too

The boot 36 job with ASPXX=1: an `as` wrapper (gcc -B through KAFLAGS,
and COMPILER_PATH for arch/x86/boot, compressed/ and realmode/rm, which
build their AFLAGS without KAFLAGS) runs pxx's gasfront for all 42 .S
objects of the disk config and for gcc's own output of the 16-bit
setup's C: 175 assemblies, no kernel object left to GNU as. Every link
is nld's (30). PXX-SHELL: done, PXX-VDSO: ok, init 908K
(linux-boot/boot37-disk-pxx-as-ld-console.txt).

    seven -w -c 8 -t 90m -- 'ASPXX=1 JOBS=8 bash tools/nodisx/linux/.boot-ld-job.sh'

What gasfront needed on the way:

- `"M"`/`"S"` sections keep SHF_MERGE/SHF_STRINGS and their entry size.
  Without them ld -r kept gasfront's `.discard.annotate_insn` apart from
  the C objects' and objtool stopped: "unannotated intra-function call".
- `.base64`, which gcc 15 writes for a long byte array (vdso-image-64.c).
- `notrack`, the 3E prefix of gcc's switch jump under -fcf-protection
  (compressed/misc.c).

objtool also warns "data relocation to !ENDBR" for pxx-compiled C
functions whose address sits in data (pci_root_ops, kobj_sysfs_ops):
pxx starts no function with endbr64. Harmless where IBT is not
enforced (QEMU without CET); a real IBT machine would trap. Fixed since:
done/bug-c-no-endbr64-under-fcf-protection.md (endbr64 at every entry; 0 warnings).

Left: the 16-bit setup's C, compiled by gcc (assembled by pxx), below.

## 2026-12-29: IBT, unsigned char, static calls

The disk kernel rebuilt with -fcf-protection=branch (endbr64 at every
entry, done/bug-c-no-endbr64-under-fcf-protection.md), -funsigned-char
(Linux 6.2+ has every char unsigned; the census had dropped it, so every
earlier pxx kernel had signed char), and static calls compiled direct
(done/bug-c-a-call-through-a-functions-own-address-is-indirect.md). It
boots to PXX-SHELL: done with GNU as/ld and with pxx's (30 nld links, 175
pxx assemblies).

On the way the direct static calls stopped the boot before any console
line: a call into another object is `addr32 call` (67 E8), and the kernel
checks for E8 at a static call site before it patches it. Bisect:
arch/x86/events/core.o. A call to __SCT__* is now `call rel32; nop`.

objtool's remaining 40 warnings are the trampolines themselves:
backlog/bug-c-linuxs-static-call-trampolines-lose-their-section-and-noendbr-mark.md.
The disk job's output goes to $SEVEN_CACHE/lx/dj.log and lj.log now: the
make output it printed was cut to 8 lines, which once read as "no
warnings".

Kernel flags the census does not hand pxx (it gives pxx its own
--emit-obj -O2 -ffreestanding -mcmodel=kernel -mno-red-zone
-mgeneral-regs-only, then -I/-D/-U/-include, -fcf-protection and, since
2026-12-29, -funsigned-char):

- `-ftrivial-auto-var-init=zero` (CONFIG_INIT_STACK_ALL_ZERO): locals
  without an initializer start zeroed. pxx refuses the flag; the kernel
  works without it, but reads of uninitialised stack are not zero.
- `-fzero-init-padding-bits=all`: `{}`/`= {0}` clear a union's padding
  too. pxx refuses the flag; what it does today is unmeasured.
- `-fmin-function-alignment=16`, `-falign-*`: placement only.
- `-fshort-wchar`: wchar_t 16 bits (the EFI stub, not in the disk config).
- `-fomit-frame-pointer`, `-fconserve-stack`, `-mskip-rax-setup`,
  `-fstrict-flex-arrays=3`: code shape only, or diagnostics.


## The 16-bit setup (arch/x86/boot/*.c): what it needs

gcc builds these 20 files `-m16 -march=i386 -mregparm=3 -Os`: 32-bit code
assembled under `.code16gcc`, which makes gas put an operand-size (66)
prefix on every 32-bit operation and an address-size (67) prefix on every
32-bit memory operand, and use `calll`/`retl` (66 E8, 66 C3). setup.ld
asserts `_end <= 0x8000`; gcc's setup.bin is 14.7 KB.

Measured with pxx --target=i386 --emit-obj -mregparm=3 (2026-12-29):

1. asm/asm.h's rip_rel_ptr, an unused static inline with
   `leaq %c1(%%rip)`, stopped every file. Fixed: a rip-relative operand
   in a static or header routine poisons it, as an unknown instruction
   does (only a call of it is refused).
2. Fixed next: `"+m"`/`"=m"` operands on i386, bt/bts/btr/btc and
   set<cc> in the i386 text engine, segment overrides (`%fs:`, boot.h's
   rdfs/wrgs) and `lock`. A poisoned static body was silently called
   (compiled after its callers, or folded as empty): now refused.
   With these, 14 of the 20 files compile. Left: `mov %cr0` and
   fninit/fnstsw/fnstcw (cpuflags.c), a local label in a header (pm.c),
   `lcallw *m`, the `"bdS"` constraint (video.c), and code referring to a
   `.videocards` data object (video-bios/vesa/vga.c).
2b. SIZE is the real blocker. With `--dce --no-nil-check` (and crtl's
   weak `__pxx_` helpers no longer rooted by DCE) those 14 objects are
   48 KB of .text against gcc's 7.3 KB; setup has 32 KB for everything.
   kbd_flush is 126 bytes against 20. Where it goes, in order: a 16-byte
   stack realignment around every call (about 25 bytes a call) although
   the flags say -mpreferred-stack-boundary=2; a PIC base thunk
   (call/pop) in every function under -fno-pic; all three callee-saved
   registers saved in every function; rel32 jumps and imm32 where short
   forms fit; compare-to-bool sequences. Each is a separate i386 codegen
   change; the 16-bit pass below only makes sense after them.
2c. Done: -mpreferred-stack-boundary=2 makes an i386 call site a plain
   sub/add esp (13 bytes a call), and -fno-pic drops the PC anchor and
   addresses data absolutely (R_386_32). The 14 objects: 42.8 KB against
   gcc's 7.9 KB. What remains is the backend itself: no register
   allocation (every value goes through the stack), and C's int-width
   idioms lowered in 64 bits: strchr's `(char)c` is
   `((x & 0xff) ^ 0x80) - 0x80` on register pairs pushed to the stack,
   where gcc writes one movsbl. That takes an i386 backend several times
   denser, which is a project of its own, not a step of this goal. realmode
   (also 16-bit) waits on it too; vdso32 (32-bit, no size limit) does not.
2d. 2026-12-29, three peepholes on the 14 objects (code bytes, same flags):
   42844 -> 42046 parameter copies with a disp8; -> 37199 a 64-bit
   &, |, ^, + with a constant whose high word is zero done on the low word
   (C's promotions make `c & 0xff`, `(u32)x`, `x + 1` 64-bit here: a
   spilled pair each); -> 35491 a 32-bit constant right operand as the
   instruction's immediate. Histogram of what is left (objdump over the
   objects): frame loads and stores of every value (`mov -N(%ebp),%eax`
   1004, `mov %eax,-N(%ebp)` 606), push/pop around binops (~1400), the
   callee-saved spills and their restores at every return (~730 movs), a
   second epilogue after a final return. The first two want register
   allocation; the last two want the body's register use and its jump
   targets known at the prologue and at the end. Step 3's prefixes then
   add to whatever is left.
   Later the same day: compare-and-branch on the compare's flags, a local
   as the right operand, no dead final epilogue, one epilogue per
   function: 31823. The three video drivers now compile too (named data
   sections that code writes): 39289 for 17 files. The room for the C code
   is about 25.0 KB (gcc's setup.elf less its C code). The rest of this
   work is backlog-umbrella/umbrella-a-16-bit-x86-target-with-register-allocation.md
   (owner decision 2026-12-29: a 16-bit target, register allocation, int
   stays 32 bits as under gcc -m16).
3. Then the 16-bit encoding itself. pxx's i386 code generator writes
   bytes directly (about 640 raw EmitB beside EmitAsm386), so the prefixes
   cannot be added at one place in the encoder. The contained way is a
   pass over the finished i386 .text, as an assembler's `.code16gcc` is:
   decode each instruction, add 66 to every 32-bit operand size and drop
   it from a 16-bit one, add 67 to every 32-bit memory operand, rebuild
   the intra-section branch displacements (rel8 that no longer reach
   become rel32), and move every relocation and symbol offset in .text by
   the bytes inserted before it. The size limit has to be measured once
   that exists.

## 2026-12-29: one build, all of it by pxx, boots

tools/nodisx/linux/allpxx/allpxx.sh builds the disk config (tinyconfig
plus virtio, ext2 and the test shell; the same .config as gcc's) with
every C file (kcc.py: pxx, -m16 for the setup), every .S file (pxx's
preprocessor and gasfront), the linker scripts (pxx --dump-pp) and every
link (nld) by pxx. gcc answers the Kconfig/kbuild probes and builds the
host tools; GNU ld links only those. check.py audits the logs: every link
input of the image is pxx-made. GNU ar, nm, objcopy and strip are still
used (startup/*.pi.o is pxx's object renamed by objcopy).

Seven job 20261229-214201-b31c: boots to PXX-SHELL: done, vDSO ok, setup
output the same as gcc's, setup _end 0x7ea0 (352 bytes left; vga, vesa
and bios video are in; a defconfig with CONFIG_EDD does not fit). Output
kept in $SEVEN_CACHE/lx/allpxx (config, commit, logs, check.txt).

Fixes it took: bug-c-inline-asm-test-of-a-global-stays-absolute (the
triple fault after decompression), the .ascii-with-operands, monitorx,
stringize-backslash, asm-comment-paren, hash-line and const-fold tickets
of the same day.
