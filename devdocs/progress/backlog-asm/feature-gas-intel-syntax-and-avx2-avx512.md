---
title: "gas: .intel_syntax noprefix in .S, with the AVX2/BMI2/AVX-512 instructions libgcrypt's SHA code uses"
status: backlog
owner: ""
prio: 25
area: asm
created: 2026-12-04
found-by: pxx2's GRUB 2.14 x86_64-efi census (7 libgcrypt sha*-amd64.S)
---

libgcrypt's sha256-{ssse3,avx,avx2-bmi2}-amd64.S and
sha512-{ssse3,avx,avx2-bmi2,avx512}-amd64.S are written in `.intel_syntax
noprefix` inside C macros. gasfront reads AT&T only ("`.intel_syntax` is
not supported; this frontend reads AT&T").

What it would take, measured over the 7 files:
- an Intel-syntax operand reader for gasfront (`[rsp + _XFER + 1*4]`,
  `qword ptr`, operand order reversed);
- VEX instructions pxx does not encode yet: vpaddd/q, vpxor, vpor, vpand,
  vpsrld/q, vpslld/q, vpshufb, vpshufd, vpalignr, vperm2i128, vpblendd,
  vmovq, vpmovzxbq; BMI2 rorx, andn;
- EVEX (AVX-512), which pxx has no encoder for at all: vprorq, vpternlogq,
  vpermt2q, vshufi64x2, vmovdqa64, kmovd, kxord.

NOT needed for a working GRUB: one make variable, CPPFLAGS_GCRY_ASM,
switches both the .S files and sha256.c/sha512.c. Without
-DHAVE_INTEL_SYNTAX_PLATFORM_AS the files preprocess to nothing and the C
side stops calling them (generic C plus the SHA-NI inline asm, which pxx
builds since feature-c-inline-asm-ssse3-and-sha-ni). Only hash speed is
lost, in a bootloader. Build this if a project needs Intel-syntax
assembly for its own sake.
