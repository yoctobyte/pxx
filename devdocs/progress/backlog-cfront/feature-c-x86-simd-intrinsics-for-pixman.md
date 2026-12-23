---
slug: feature-c-x86-simd-intrinsics-for-pixman
track: C
prio: 30
type: feature
status: backlog
owner: unassigned
created: 2026-11-28
found-by: pxx2 (Panorama all-pxx program; a Nodisx session asked for it, as with mbedTLS's AESNI_C)
tags: [cfront, crtl, simd, intrinsics, pixman, panorama, performance]
summary: "pixman's x86 fast paths (pixman-mmx.c, pixman-sse2.c, pixman-ssse3.c) are written with <mmintrin.h>, <xmmintrin.h>, <emmintrin.h> and <tmmintrin.h>, which gcc implements over __builtin_ia32_* and vector types. pxx has neither, so the all-pxx pixman replay builds with -Dmmx=disabled -Dsse2=disabled -Dssse3=disabled, for gcc's reference build too. That is a workaround until this ticket. Panorama renders at 4K through WLR_RENDERER=pixman, so these paths carry the frame time. Wanted: the intrinsic headers pixman uses (pxx's own, written from the Intel intrinsics guide, not copied from gcc or clang), the __m64/__m128i types, and encodings in the backend."
---

# x86 SIMD intrinsics for pixman's fast paths

Status in the replay recipe (/data/tmp/deps-replay.sh, pixman line): SIMD
off until this ticket.

What pixman 0.46.4 uses (to count before starting):
- pixman-mmx.c: `__m64` and `_mm_*` from <mmintrin.h>/<xmmintrin.h>
  (pmulhuw, packuswb, punpck*, pshufw, movntq ...).
- pixman-sse2.c: `__m128i` and <emmintrin.h> (_mm_load_si128,
  _mm_unpacklo_epi8, _mm_mulhi_epu16, _mm_packus_epi16, _mm_adds_epu8, ...).
- pixman-ssse3.c: <tmmintrin.h> (_mm_shuffle_epi8, _mm_alignr_epi8).

Shape of the work:
1. Vector types: `__m64` (8 bytes), `__m128i`/`__m128`/`__m128d` (16
   bytes, 16-aligned), passed and returned in xmm per SysV. The vector
   extensions gcc's headers lean on (`__attribute__((vector_size(16)))`) are
   one way in; a pxx-only intrinsic set lowered straight to instructions is
   the other. Decide that first.
2. Headers in lib/crtl/include, licensed Zlib, written from the Intel
   intrinsics guide.
3. Encodings: asmenc already has much of SSE2 integer (from
   feature-c-inline-asm-sse-and-aes-ni). The codegen needs xmm register
   allocation for these values.
4. Test: pixman's own test suite (scaling, blitters-test, the checksums) with
   SIMD on, compared against gcc, and the Panorama 4K "slow frame" numbers
   before and after.

Related: done/feature-c-inline-asm-sse-and-aes-ni (the inline-asm side),
done/feature-c-builtin-ia32-pause.

## 2026-12-22 (pxx2): step 1, correct intrinsics without vector types

The "pxx-only intrinsic set" road, the cheap version: crtl's <emmintrin.h>,
<tmmintrin.h>, <xmmintrin.h>, <pmmintrin.h> and <mmintrin.h> (Zlib, written
from the Intel guide). __m128i is a 16-aligned union passed in memory. Each
arithmetic intrinsic is inline asm: movdqu both operands into xmm0/xmm1,
one instruction, movdqu back. Moves, sets and shuffles by an immediate are
C on the lanes. asmenc gained the packed-integer set (66 0F xx: add/sub
with saturation, mullo/mulhi/madd, packs, unpacks, compares, avg/min/max,
the by-xmm shifts; 66 0F 38 xx: pmaddubsw, pabs*, phadd*, packusdw and the
SSE4.1 min/max/mulld), plus pshuflw/pshufhw, pmovmskb, pextrw and pinsrw.
Test c_crtl_sse2_ssse3_intrinsics: 35 rows byte-identical to gcc's
intrinsics, at -O0 and -O2.

Covers every intrinsic pixman-sse2.c and pixman-ssse3.c use. MMX
(pixman-mmx.c) is not done: keep -Dmmx=disabled. The ABI note: a __m128i
argument goes in memory, not xmm, so pxx and gcc objects must not pass one
to each other.

Next: replay pixman with -Dsse2=enabled -Dssse3=enabled and run its tests,
then the 4K frame time. Speed is not known yet: every intrinsic costs a
load, an op and a store. Real vector values in xmm registers is step 2.

2026-12-23, the replay (tools/nodisx/pixman/simd.sh, pixman 0.46.4, static,
sse2+ssse3 on, mmx off, on seven): gcc 35/35; pxx 26 ok, 1 fail, 8
timeouts at meson's 30 s x40.
- The timeouts are speed, about 20x gcc (glyph-test 16 s vs 338 s).
- filter-reduction-test: checksum 0x63CC8F34, expected 0x02169677. It is
  the SAME with PIXMAN_DISABLE="sse2 ssse3" and with "ssse3", so the
  intrinsics are not the cause: pxx's compile of the generic C paths (or
  of the test) differs from gcc somewhere. pxx's test linked against
  gcc's libpixman fails with the same checksum, so the culprit is on the
  test side: filter-reduction-test.c or test/utils (libtestutils). The
  other mix aborts on glibc's stdio-handle check, as crtl-mode objects
  do. Next: compile those test files one by one with gcc.
- The recipe undefines HAVE_GCC_VECTOR_EXTENSIONS, HAVE_FLOAT128,
  HAVE_FEENABLEEXCEPT and HAVE_FEDIVBYZERO in pixman-config.h: pxx has no
  vector_size types or __float128, and crtl no feenableexcept/FE_DIVBYZERO
  traps. Each is a gap of its own.

2026-12-23, replay 2 (7840613bdd content, seven, 70 min): pxx 35/35, gcc
35/35, no test differs, 0 pxx compile failures. filter-reduction was
bug-c-a-float-constant-in-an-integer-array-initializer-was-zero (the
fixed-point table read as zeros), fixed in 7840613bdd; the 8 earlier
timeouts all finish inside meson's 30 s x40. What is left here: speed
(about 20x gcc, step 2 above), MMX, and the three config.h gaps (vector
extensions, __float128, FP exception traps).

2026-12-23: __m128i & co are GNU vector types and travel in xmm registers as
under gcc, so the ABI note above no longer holds; pxx and gcc objects may
pass them to each other. vector_size works in C and C++, so the recipe can
drop the HAVE_GCC_VECTOR_EXTENSIONS undef. Left: speed (values still live in
memory between intrinsics), MMX, __float128, FP exception traps.

2026-12-23, speed: a call of a one-instruction intrinsic is that instruction
now (cvector.inc CVecIntrinsic, IR_BLOCK_MEM with VEC_OP_FLAG), and vector
locals stay cached in xmm2..xmm7 until something else may have changed them
(ir_codegen.inc X64Vc*). Values are still written to memory each time. A copy
of up to 64 bytes is word moves instead of `rep movsb`, for every record in
every language, and a vector crosses a call in one 16-byte move. A
pixman-style OVER loop: 10.9 s before, 0.33 s now, gcc -O0 0.36 s, gcc -O2
0.035 s. The compiler's own build got a few percent faster from the copies.
80 random programs at 3 levels print what gcc's build prints.

Rows c_sse2_values_in_registers, c_struct_copy_sizes.

Later the same day: at -O2, a small static function of straight-line vector
code is copied into its callers (cvector.inc CVecKeepBody, CVecInline), with
`*p` of an argument `&v` being v itself (the same loop: 0.15 s), and a vector
temporary is stored only when its register is given up while a read is left
(ir_codegen.inc X64VcScan, X64VcDirty; 0.08 s at -O2, gcc -O2 0.035 s).
100 random programs with such helpers print what gcc's build prints, at the
default level, -O2 and -O3. Row c_sse2_inlined_helpers.

Left for speed: helpers with an `if` or a loop stay calls; a named local is
still stored at every write; extract, insert, movemask and the _mm_set family
are functions (inlined ones, lane by lane).

2026-12-23, later: the GNU vector operators on 16-byte vectors are SSE2
instructions too (cvector.inc CVecFastBinop, CVecFastShift): + - & | ^ ~ and
unary -, * of 16 and 32 bits, shifts by a constant, all comparisons up to 32
bits, and + - * / and comparisons of floats and doubles. They were loops over
the elements. Still so: a scalar operand other than a shift count, / and %,
* of 8 and 64 bits, 64-bit comparisons, 8-bit shifts, plain char elements
where signedness matters. <xmmintrin.h> includes <emmintrin.h>, as gcc's does,
so the recipe builds pixman's tests with vector extensions on.
100 random programs print what gcc's build prints, at three levels. Rows
c_vector_operators_random, c_crtl_xmmintrin_includes_emmintrin.

The recipe had compared unoptimized pxx code with gcc -O3, and most of its
"20 times" was crtl's memset (perf-crtl-memset-and-memcpy-moved-one-byte-at-
a-time). At -O2 now, seconds pxx / gcc: blitters-test 1 60000 1.84 / 0.30,
scaling-test 1 60000 1.50 / 0.27, glyph-test 1 3000 7.8 / 0.71, solid-test
1 60000 27.4 / 1.79. What is left there is scalar code of pixman's tests
(convert_pixel, get_shifts, convert_channel), not SIMD.

2026-12-23, evening: the float, SSE4 and AES intrinsics, and those that take or
give a scalar (_mm_set*, extract, insert, movemask, cvtsi128_si32 ...), are
instructions in place too (done/perf-crtl-sse-intrinsics-as-single-instructions).
Prio 30: pixman's sse2 and ssse3 paths work and are fast. Left: MMX (pixman does
not use it where it has sse2), helpers with an `if` or a loop stay calls, a named
local is stored at every write, __float128 and FP exception traps.
