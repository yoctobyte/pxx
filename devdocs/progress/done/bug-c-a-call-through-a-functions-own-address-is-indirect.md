# bug: a call through a function's own address is indirect

Found 2026-12-29 on the all-pxx Linux disk kernel built with
-fcf-protection=branch: after every pxx body had its endbr64, objtool still
warned 40 times on vmlinux.o, every time for a static call trampoline:

    vmlinux.o: warning: objtool: .data.__pxx_asmsec_6008+0x173: data relocation to !ENDBR: __SCT__x86_pmu_set_period+0x0

Linux's `static_call(name)(args)` is

    ({ static void *__addressable = &__SCK__name; (&__SCT__name); })(args)

gcc calls `__SCT__name` directly; objtool records the site in
.static_call_sites and the kernel patches it. pxx took the callee as a value:
the address from a data slot (the R_X86_64_64 objtool saw), a nil check and
`call *%r11`. So the site was no static call site, and on an IBT CPU the call
would trap: a trampoline has no endbr64, by design. The same for plain
`(&f)(x)` and `(*f)(x)`.

## Fixed (2026-12-29)

ir.inc, AN_CALL_IND: when the callee, through `*`, a comma's right arm or
the `&` a statement expression yields, is AN_PROCADDR of the very function
the call's signature names, the call lowers as AN_CALL, after the callee
expression's side effects. A pointer variable, or a cast to another
signature, is still called through.

Test: c_a_call_through_a_functions_own_address_is_direct (results at -O0 and
-O2, the callee's side effect first, and an object in which only
via_pointer calls through a register).

The direct calls then stopped the kernel before its first console line
(bisect: arch/x86/events/core.o): a call into another object is written
`addr32 call rel32` (67 E8), and __static_call_validate wants the E8 at the
site objtool records before the kernel patches its five bytes. elfwriter:
a call to __SCT__* is `call rel32; nop` (the same six bytes, the call
first). Test: c_a_static_call_site_starts_with_its_call.
