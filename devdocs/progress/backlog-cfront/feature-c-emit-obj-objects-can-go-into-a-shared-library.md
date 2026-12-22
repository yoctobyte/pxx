---
slug: feature-c-emit-obj-objects-can-go-into-a-shared-library
track: C
prio: 50
type: feature
status: backlog
owner: unassigned
created: 2026-12-22
found-by: pxx2 (systemd 259 meson tests on a pxx build, umbrella-pxx-compiles-systemd slice 2)
---

# pxx --emit-obj objects cannot be linked into a shared library

systemd's tests link against libsystemd-shared-259.so, and libsystemd.so /
libudev.so are built too. With the pxx objects in place of gcc's, ld refuses:

    relocation R_X86_64_TPOFF32 against symbol `__pxx_crtl_static.crtl_rh'
    can not be used when making a shared object; local-exec is incompatible
    with -shared

Every pxx object carries crtl's thread-local state in the local-exec TLS
model (fs:-offset, which is fixed at link time for the executable only). A
shared object needs initial-exec (a GOT slot with R_X86_64_GOTTPOFF; fine for
a library loaded at startup, like libsystemd-shared) or general-dynamic
(__tls_get_addr).

Measured on the 45 libsystemd + libudev tests: 6 link statically and run
(5 pass like gcc's, test-bus-error crashed on an object compiled before
da8ff069cb; see the umbrella log). The other 39 need the .so.

Fix: an option (or the default under -fPIC/-shared intent) for initial-exec
TLS in --emit-obj: the TLS-address sequence becomes
`mov rax, [rip + sym@GOTTPOFF]; add rax, fs:0` (or `mov rax, fs:[rax]` per
access). The replay recipe passes it for objects that go into a .so.
Related: bug-c-thread-local-storage-still-shares-one-copy-off-x86-64,
frank's 66c4c251ef (libc's TLS for linked executables).

## Step 1 (2026-12-22, pxx2)

`-ftls-model=initial-exec` (and `local-exec`, the default) are accepted. Under
initial-exec a `static` __thread is reached through the GOT like an extern one
(R_X86_64_GOTTPOFF against the variable's local STT_TLS symbol,
ObjDataLocalTlsSymIdx). The TLS relocations then link with `gcc -shared`.
`-fPIC` is still refused.

What stands next, measured on a two-thread-local library:

- PC32 against the object's own GLOBAL symbols (crtl's weak exports and the
  user's): ld refuses them in -shared. `-Wl,-Bsymbolic` gets the .so linked.
- The executable link then fails: `errno: TLS definition in libc.so.6
  mismatches non-TLS definition in libt.so`. The .so exports crtl's state.
- A design question needs an answer before more code. crtl inside a .so is
  either HIDDEN (no clash with libc, but each module gets its own heap, FILE
  table and errno, and systemd passes malloc'd strings across the library
  boundary for the caller to free) or INTERPOSABLE (one crtl per process, the
  first definer's; calls need PLT32, function addresses GOTPCREL, and crtl's
  errno must be TLS to match libc). Hidden data plus interposable code mixes
  the two and splits fopen/fclose state.
- systemd compiles with `-fvisibility=hidden` (2158 of its commands). Done
  in step 2 below.

## Step 2 (2026-12-22, pxx2)

`-fvisibility=hidden|default` is accepted and an explicit
`visibility("default")` is recorded, so systemd's `_public_` still exports.
Symbol for symbol like gcc (test c_fvisibility_hidden). crtl's copies are
not affected.
