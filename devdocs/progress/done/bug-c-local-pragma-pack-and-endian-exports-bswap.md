---
slug: bug-c-local-pragma-pack-and-endian-exports-bswap
title: "C: `#pragma pack` in a function body, and crtl's <endian.h> exporting bswap_32"
track: C
prio: 70
type: bug
status: done
created: 2026-12-12
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "FIXED 2026-12-12. Two of cmake 3.31.9's C units. (1) libarchive's zipx_lzma_alone_init packs a local struct with #pragma pack inside the function body; the C parser took the __PXX_PACK marker only at file scope (\"call to undeclared function: __PXX_PACK\"). ParseCBlockAST now applies it as a block item. (2) crtl's <endian.h> included <byteswap.h>, so every program reaching it (<stdlib.h> -> <sys/types.h>) got the macro bswap_32, and librhash's own `static uint32_t bswap_32(uint32_t x)` (its non-GCC-4.3 arm; pxx announces __GNUC__ 2) expanded into garbage (3 units). The swaps now live under the reserved __bswap_16/32/64 in pxx/bswap.h, as glibc's bits/byteswap.h has them; <endian.h> uses those and <byteswap.h> publishes bswap_N on top. Test test/c_local_pragma_pack_and_own_bswap.c. Also tools/replay/compdb.py made OUTDIR absolute: each unit runs with cwd=its build dir, so a relative OUTDIR failed every unit with \"could not create the output file\". cmake C replay: 541/546; the 5 left are crtl gaps (futimesat, lchmod, pthread_setaffinity_np, IPV6_RECVERR, struct linger)."
---
