---
title: "Nodisx: GRUB built by pxx"
status: done
owner: pxx2
prio: 20
area: nodisx
created: 2026-12-04
found-by: Nodisx (lib/stage-grub.sh builds GRUB with gcc)
---

Nodisx builds GRUB with the host's gcc (Nodisx lib/stage-grub.sh). Low
priority: Limine is the installer's loader (tools/nodisx/limine is built
by pxx). Kept so the Nodisx board (docs/COORDINATION.md) can link it.

First step when picked up: a census in the style of the GPU one. Log
GRUB's gcc compiles (cclog.sh), replay them through pxx, and group the
first errors.

## Census, 2026-12-04 (pxx2)

GRUB 2.14 (Nodisx's pinned tarball, sha256 bc8d3c73...) built by gcc for
x86_64-efi and i386-pc. Every compile was logged through
tools/nodisx/gpu/cclog.sh as CC and TARGET_CC, and the target compiles
(-nostdinc/-ffreestanding: kernel and modules) were replayed through pxx with
Rainyday's tools/rump-pxx/pxxcc.py. The ~490 host-tool compiles per platform
(grub-mkimage etc.) are not in this census. Scratch: /data/tmp/pxx2-grub.

Replay flags: `--freestanding -include predefNN.h` (+ `-msse2` on EFI,
`--target=i386` on pc). predefNN.h is `gcc -std=gnu99 -mNN -ffreestanding
-dM -E` with an #undef before each line, as the GPU census used gcc's
predefines. It has to be the gnu99 dialect GRUB compiles in: gcc 15's default
(C23) makes `bool` and `nullptr` keywords and stops ~490 files.
Without it, pxx's `__GNUC__` 2.7 fails GRUB's safemath.h check
(gcc >= 5.1) in ~170 files.

The gcc build itself compiles everything. It stops only at moddep.lst:
genmoddep.awk needs gawk (asorti), and the host's awk is mawk.

### x86_64-efi: 517 of 531 sources compile

Fixed on the way, in pxx2's next batch:
- `(*&p)->field` resolved the wrong record: GRUB_AS_LIST_P, ~125 files
  (CNodePtrElemRec; test c_deref_of_address_keeps_record).
- `__builtin_{add,sub,mul}_overflow_p` (libtasn1 decoding.c).
- Freestanding .data: a packed bit-field table, whose access window passed
  the object's end (unidata.c), and an array compound literal decayed in a
  member initialiser (tests/legacy_password_test.c). Test
  c_freestanding_static_data_grub.
- jpeg.c's float needs only -msse2, which GRUB's EFI build allows.

Left, all assembler (frank-user's area, reported to them):
- inline asm: `callq` (lib/i386/backtrace.c), `shufps` (sha256-intel-shaext.c),
  `divq` (mpi/mpih-div.c), an operand tied to an earlyclobber "=&r"
  (mpi/mpih-const-time.c);
- .S: `.intel_syntax` (7 libgcrypt sha*-amd64 files), `%rax` in an
  expression (3, lib/i386/relocator64.S).

Filed while here: backlog-cfront/bug-c-a-packed-bitfield-may-cross-its-unit-in-gcc-and-pxx-moves-it-to-the-next
(GRUB's grub_unicode_compact_range is 6 bytes in gcc, 7 in pxx).

### i386-pc: 80 of 528 (before the fixes above)

- 274: no C static data on i386. CPlaceGlobalInData is gated to x86-64 (and
  the ESP freestanding object, and i386 weak definitions), and the i386
  object writer emits no CDataReloc (R_386_32 in .rel.data). So even
  `int x = 5;` is a store in the init thunk, and --freestanding refuses it.
  The main i386 item: the writer's relocations plus the gate.
- 144: `__int128` does not exist on i386, and the overflow builtins (via
  safemath.h) expand to it. 32-bit operands would fit `long long`. 64-bit
  ones need a different check.
- Real-mode .S (boot.S, diskboot.S, cdboot.S, startup.S, the drivemap and
  mmap helpers): `.code16` indirect jmp, 16-bit addressing, 16-bit symbol
  fields, `.org` backwards, `.data` subsections. Plus inline asm `pushfl`,
  `outb`/`outl` and `hlt`, which pxx's i386 assembler does not encode.

Next: the host tools (grub-mkimage, grub-mkrescue), then linking kernel.img
and the modules.

### i386-pc re-measured, 2026-12-04 later (pxx2): 479 of 528

- i386 objects in static-data mode bake C initialisers (feature-c-i386-objects-bake-c-initialisers):
  80 -> 354; nothing is refused for run-time initialisation any more.
- The overflow builtins without __int128 (test c_overflow_builtins_without_int128):
  354 -> 479.
- The 48 left are all assembler, frank-user's area. Inline asm on i386:
  `rep` prefix (16), `bsrl` (4), `in`/`out` b/w/l, `pushfl`, `hlt`, `cli`,
  `xchgl`, `calll`, a shift count, `movw` with trailing text, one operand form
  the text sink cannot write. Real-mode .S: 16-bit symbol fields in movw
  (boot, diskboot, cdboot, drivemap, mmap_helper), 16-bit addressing in
  .code16 (relocator16, reboot_trampoline), an indirect jmp in startup.S,
  `.org` backwards in boot.S, and a `.data` subsection in gdb/machdep.S.

x86_64-efi (with frank-user's 839585e8a2): only relocator16.S and the 7
`.intel_syntax` libgcrypt files are left. The recipe will pass
CPPFLAGS_GCRY_ASM without -DHAVE_INTEL_SYNTAX_PLATFORM_AS (generic C plus
SHA-NI). An Intel-syntax reader is backlog-asm/feature-gas-intel-syntax-and-avx2-avx512.

### x86_64-efi BOOTS, 2026-12-05 (pxx2): 523 of 532 objects from pxx

GRUB 2.14 x86_64-efi with 523 pxx objects links all 293 modules, and
under qemu+OVMF the pxx image's script output is byte-identical to the
gcc image's, through PXXGRUB-DONE. The script covers memdisk, cat,
sha256sum, regexp and ls. The fixes this took, each with a row:

- --private-runtime (cprivrt): every module carried the pxx runtime as
  exports, and genmoddep reported 17436 duplicate symbols.
- RELA fields are zero (crelaz). GRUB's mkimage and module loader add the
  field, as for REL; pxx had baked displacements into 104 of 197 PC32
  fields.
- `__attribute__((used))` keeps a static function (cattrused). Without it
  grub_mod_init was dropped, and halt.mod and others had no init.
- A call through an `__attribute__((ms_abi))` pointer is Win64 (cmsabi).
  Every EFI protocol call was SysV, and the firmware raised #GP in kern/efi.
- `sizeof "literal"` in a braced initializer (csizeofstr). gnulib's
  regerror index table was one zero, and regerror aborted.
- A GNU range designator with expression bounds (crangeexpr). gnulib's
  utf8_sb_map was all zero, so no bracket expression matched.

532 of 532 from pxx, 2026-12-05 evening, with the boot still identical.
lib/setjmp.S is now from pxx too (frank-user, as of 7de70f1f85). The pxx
build is configured without -DHAVE_INTEL_SYNTAX_PLATFORM_AS (swapobjs.py
SWAP_UNDEF), so libgcrypt's sha256/sha512 use generic C plus SHA-NI and its
Intel-syntax AVX .S files preprocess to nothing. That is a configure
choice, not a gap: hashing is slower, and an Intel-syntax reader stays
backlog-asm. Before that the count was 525, with the 7 .S files left.
Two later fixes got there: the ms_abi entry stub (row cmsabidef) took
loader/efi/linux.c, and the float-constant fold (row cfltfold) took
video/readers/jpeg.c. jpeg.c's IDCT `(int) (0.54 * (1L << 8) + 0.5)` had
been emitted as float arithmetic. lib/setjmp.S was used
from gcc at this point.

Tools (outside the repo, /data/tmp/pxx2-grub/tools): swapobjs.py
recompiles every object with pxx. bisect.py halves the pxx objects against
a boot. bootefi.sh boots qemu+OVMF and diffs the result with the gcc run.
verifier-wrap.sh lets PC32 to imported data through, since GRUB is
-mcmodel=large and gas would emit R_X86_64_64 there.

Wider boot test (tools/bootefi-wide.sh, the same memdisk bytes for both builds):
loopback-mounted ext2, FAT and iso9660 images (ls, cat); a gzip and an xz file
compared through gzio/xzio against the plain copy; md5, sha1, sha512 and crc32
(md5 and crc32 checked against the host's md5sum and crc32 too); hexdump; cmp
both ways; regexp with two capture groups; echo -e. The 532-object pxx build
prints the same 27 lines as gcc.

## i386-pc, 2026-12-05 (pxx2)

All 513 C objects compile with pxx and the kernel and 294 modules link,
after four i386 object-writer fixes (aliases, live externals, named
sections, no .bss for extern-only arrays) and class-slot DCE on i386.
frank-user's `--target=i386` now assembles all 16 32-bit .S files
byte-identical to gas. A gcc baseline boots the wide script from an El
Torito CD (/data/tmp/pxx2-grub/tools/bootpc-wide.sh; configure picked
`-Wl,--image-base` for the kernel, so make runs with
`TARGET_IMG_BASE_LDOPT=-Wl,-Ttext`, in the gcc tree too).

The pxx build does not boot yet. Two blockers:

1. **No -mregparm=3 / -mrtd.** GRUB i386-pc compiles every C file with
   both: the first three integer args in eax/edx/ecx, and the callee pops
   the rest (not for variadics). pxx's i386 C code generation has neither,
   so pxx C and the hand-written .S (startup, BIOS calls, setjmp) disagree
   at every call between them.
2. **Kernel size.** grub-mkimage needs kernel + .bss below 0x68000 - 0x9000.
   pxx: .text 257 KB, .data 68 KB, .bss 73 KB = 398 KB, about 10 KB over;
   gcc -Os: 27 + 2 + 30 KB. Most of it is i386 code density (misc.o 51 KB
   against 5.9 KB). Smaller wins: every object still carries ~1.5 KB of
   runtime error/Variant strings no live code reads (no string-pool DCE)
   and ~0.9 KB of runtime bodies.

### i386-pc boots, 2026-12-05 later (pxx2)

Both blockers are gone. pxx has `-mregparm=N`, `-mrtd` and
`-freg-struct-return` (and the regparm/cdecl/stdcall attributes). The
kernel is 379901 bytes against the 389120 limit, after dropping the unit
finalisers from main-less objects and dead runtime .bss on i386. The last
fault was an empty `asm("" : "=r"(p) : "0"(val))` that dropped the copy:
grub_absolute_pointer, which the serial driver uses for the BIOS COM-port
table. With all 513 C objects from pxx (gcc's .S), the wide script under
SeaBIOS prints the same lines as gcc's build. bootpc-wide.sh now embeds
every module the script needs, as bootefi-wide.sh does, so the i386-pc
output equals the x86_64-efi output line for line.

Size margin is about 9 KB. The code-density gap (i386 .text about 9x gcc -Os)
and the dead runtime strings per object are still the levers if it grows.
frank-user then relinked it with the 17 .S files assembled by pxx
(--target=i386; efiemu64_s.S is built 64-bit and is not in the image):
GRUB i386-pc entirely from pxx boots the wide script with output identical
to gcc's (/data/tmp/pxx2-grub/build-dpx-pc, boot-dpx-pcwide).

Later the same day: i386 objects no longer carry string literals no live code
reads (Obj386DropDeadLiterals; the runtime's messages were 1.5 KB of every
object's .data). Kernel 331965 bytes against the 389120 limit, about 57 KB
margin; the all-pxx boot is still identical to gcc's.

## Host tools, 2026-12-11 (pxx2)

The host-tool replay (x86_64-efi build, 322 sources: grub-mkimage and the
other utilities, gnulib, libgcrypt) last ran 2026-12-09 with 287 of 322.
On master 844a1c4a56 all 322 compile:

- 33 libgcrypt files stopped at `typedef grub_uint64_t uint64_t` in
  posix_wrap/sys/types.h: grub_uint64_t is `unsigned long`, crtl's uint64_t
  was `unsigned long long`. 64df57ea8c (int64_t is long on LP64, as glibc)
  fixed them.
- gnulib glthread/threadlib.c and lock.c use <pthread.h>, which pxx refuses
  without `--threadsafe`; with it they compile. The recipe passes
  --threadsafe for the host tools (a configuration choice, not a gap).

The host tools then LINK from pxx objects, with GRUB's own make and a plain
gcc link, as busybox --separate does: swapobjs.py with
SWAP_ARGS="--threadsafe -include predefh.h" over host-x86_64-efi.log put
458 of 458 pxx objects into a copy of the build tree
(/data/tmp/pxx2-grub/build-pxxhost-efi); make relinks all 20 tools
(CCLOG must be set for the cclog.sh wrapper).

They match the gcc-built tools (tools/hostcmp.sh, same inputs to both):
- grub-mkimage -O x86_64-efi with 10 modules: the 577536-byte image is
  byte-identical; a second image (normal halt reboot) too.
- grub-script-check on a good and a broken script, grub-editenv
  create/set/list and the env block's bytes, grub-mkrelpath,
  grub-menulst2cfg, grub-mkpasswd-pbkdf2 (output length; the salt is
  random), grub-file --is-x86_64-efi, grub-fstest ls on an ext2 image,
  grub-mkimage --help: all identical.

grub-mkstandalone -O x86_64-efi (normal, ls, a grub.cfg) is byte-identical too:
4243456 bytes, module tar included. A boot adds nothing while the images
are the same bytes as gcc's.

Left: grub-mkrescue (both builds stop at /usr/local/share/grub/unicode.pf2,
which only make install provides) and the i386-pc host build.

## The recipe, 2026-12-22 (pxx2)

`tools/nodisx/grub/build.sh TARBALL PREFIX [PLATFORM...]` (host side, for
Nodisx's lib/stage-grub.sh): configure with gcc, make with `pxxcc.py` as CC
and TARGET_CC, so every compile is pxx's and a failed one stops the build.
`test.sh PREFIX WORK` boots the result against `boot.expected` (the gcc
build's output).

The old verifier-wrap.sh is gone. The 2026-12-05 boots passed only because
it let PC32 against imported data through, which GRUB's loader would refuse
("relocation out of range") once its heap sits over 2 GiB from the kernel.
pxx now takes `-mcmodel=large`: imported variables are read through private
R_X86_64_64 slots, and a slot only dead code loads is dropped. Without that
drop, every module "depended" on kernel variables named in header inline
functions, and genmoddep reported a dependency circle.

x86_64-efi through build.sh: 293 modules, the tools installed, and
test.sh PASS (pxx's grub-mkimage, pxx's modules, output identical to gcc's).
i386-pc through build.sh: 294 modules, test.sh PASS (SeaBIOS, El Torito CD, identical output). Recipe complete; Nodisx switches lib/stage-grub.sh when it chooses.
