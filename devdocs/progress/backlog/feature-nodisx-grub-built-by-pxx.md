---
title: "Nodisx: GRUB built by pxx"
status: backlog
owner: pxx2
prio: 20
area: nodisx
created: 2026-12-04
found-by: pixx (lib/stage-grub.sh builds GRUB with gcc)
---

pixx builds GRUB with the host's gcc (pixx lib/stage-grub.sh). Low
priority: Limine is the installer's loader (tools/nodisx/limine is built
by pxx). Kept so the pixx board (docs/COORDINATION.md) can link it.

First step when picked up: a census in the style of the GPU one. Log
GRUB's gcc compiles (cclog.sh), replay them through pxx, and group the
first errors.

## Census, 2026-12-04 (pxx2)

GRUB 2.14 (pixx's pinned tarball, sha256 bc8d3c73...) built by gcc for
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
