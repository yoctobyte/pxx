# bug: a compound assignment stops the const-local fold

Found 2026-12-30: the all-pxx Linux build of master 59c3798682 stopped at the
vmlinux link on an undefined `convert_from_fxsr`. arch/x86/kernel/fpu/signal.c
writes

    bool ia32_fxstate = (buf != buf_fx);
    ia32_fxstate &= (IS_ENABLED(CONFIG_X86_32) || IS_ENABLED(CONFIG_IA32_EMULATION));

and calls convert_from_fxsr/convert_to_fxsr only under `if (ia32_fxstate)`;
regset.c defines them only for 32-bit or IA32 emulation. gcc folds the
branch away; pxx did too until 96fc6ff681.

That commit taught CFoldConstLocals to refuse a variable whose node has two
parents, one of them an assignment's target (`b++` of a _Bool,
bug-c-stepping-a-bool-local-set-to-a-constant-does-not-compile). A compound
assignment `x OP= y` was built as `x = x OP y` with ONE node for both x's, so
every compound assignment of a local now looked like that and was refused.
`x = x & 0` spelled out still folded.

Bisected on seven (FPC builds of the master commits since m16-setup's branch
point): 212ccd35ae folds, 96fc6ff681 keeps the call.

## Fixed (2026-12-30)

cparser.inc, the compound-assignment lowering: a plain identifier target reads
through its own clone (an identifier has no side effects); other lvalues still
share their node, so `a[i++] += 1` evaluates its index once.

Test: c_a_compound_assignment_keeps_the_const_local_fold (a _Bool and an int
masked with `&= 0`; no undefined reference left, and main runs). The _Bool
`b++` test (c_stepping_a_constant_bool) still passes.

Not this bug: `k *= 0` (or `k = k * 0`) does not fold either form; the fold
does not know multiplication by zero.
