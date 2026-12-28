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
