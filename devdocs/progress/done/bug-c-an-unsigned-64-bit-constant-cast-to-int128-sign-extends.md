---
title: "C: an unsigned 64-bit constant cast to (unsigned) __int128 sign-extends"
status: done
area: cfront / ir / int128
created: 2026-12-23
---

    #include <stdio.h>
    #define H(x) printf ("%lx ", (unsigned long) ((x) >> 64))
    int main (void) {
      H ((unsigned __int128) 18446744073709551615UL);   /* gcc 0, pxx ffffffffffffffff */
      H ((unsigned __int128) (unsigned long) -1);      /* gcc 0, pxx ffffffffffffffff */
      H ((unsigned __int128) 9223372036854775808UL);   /* gcc 0, pxx ffffffffffffffff */
      H ((unsigned __int128) 18446744073709551615UL + 1); /* gcc 1, pxx 0 */
      return 0;
    }

The same conversion of a VARIABLE is right (`unsigned long m = UINT64_MAX;
(unsigned __int128) m` has high word 0), so it is the constant path only.

Where to look:
- ir.inc ~14686 lowers a widening cast to __int128 as `x + 0` typed 128-bit,
  so codegen widens x by x's own signedness (I128EmitValue in
  ir_codegen_i128.inc: cqo when TypeSigned, else xor edx).
- I128EmitNode's IR_CONST_INT case always sign-extends ("a constant is
  folded as a 64-bit value: sign-extend it"). If the constant reaches the
  128-bit codegen as a node typed 128-bit (folded somewhere, or the literal
  typed signed), the unsigned source is lost. A constant typed
  `__uint128` with value -1 cannot be fixed at codegen:
  `(unsigned __int128) -1` must stay all ones. The fix belongs where the
  source type is still known.

Seen in fmt's format-test (format_dec and friends):
`fmt::format ("{0}", static_cast<__uint128_t> (UINT64_MAX) * 3)` printed
2^128 - 3, and `{:x}` of UINT64_MAX + 1 printed 0. Probe:
/tmp/claude-1000/s/156743642198/fm/fp.cpp (scratch).

Fixed 2026-12-23: IROptConstFoldC (ir.inc) folded the 128-bit `x + 0` of
the cast; it now leaves a 128-bit result alone. Test
c_int128_cast_of_an_unsigned_constant_zero_extends.
