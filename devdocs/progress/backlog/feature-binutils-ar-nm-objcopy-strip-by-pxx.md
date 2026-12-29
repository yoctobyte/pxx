# feature: ar, nm, objcopy and strip of our own for the Linux build

The all-pxx Linux build (tools/nodisx/linux/allpxx, 2026-12-29) has every
C file, .S file and link of the image made by pxx and nld, but kbuild still
calls GNU binutils for:

- ar: thin archives (built-in.a, lib.a), `ar t` in check.py;
- nm: System.map, kallsyms input, the vDSO symbol checks;
- objcopy: `--prefix-symbols=__pi_` (arch/x86/boot/startup/*.pi.o),
  `-O binary` (vmlinux.bin, setup.bin, realmode.bin), the vDSO image;
- strip: the vDSO.

Asked by poke, no hurry. Done when allpxx.sh can pass AR= NM= OBJCOPY=
STRIP= of our own, the image is the same, and check.py also lists these.
Only the forms kbuild uses for the disk config are needed.
