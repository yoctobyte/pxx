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

## Step 3 (2026-12-22, pxx2): -fPIC, against the host libc's headers

That answers the design question for the common case. Compiled against
glibc's headers (`-nostdinc` plus gcc's and glibc's include dirs, as
pxxcc.py's PXXGCC_GLIBC=1 does), an object carries no crtl libc, only about
50 pxx RTL helpers (PXXAlloc, the string helpers). `-fPIC` makes those
HIDDEN, uses initial-exec TLS and PLT32 for relocatable calls. The library
then exports only the user's names, and malloc/free/errno are glibc's, one
per process. Test c_fpic_shared_library: a pxx .so used by a gcc main,
thread-locals, and a string malloc'd in the .so and freed by main; output
equal to gcc's.

Still open:
- crtl-headers objects in a .so (each library would get its own crtl
  heap): not supported, -fPIC documents it.
- Function addresses and data of DEFAULT-visibility symbols are still PC32,
  which ld refuses in -shared (needs GOTPCREL). With -fvisibility=hidden
  only the exported API is left, so few sites remain; measure on systemd's
  libsystemd-shared next.

## Step 4 (2026-12-26, pxx2): default-visibility data through the GOT

Under -fPIC a user's file-scope variable of default visibility, defined in
the object or not, is reached through the GOT (R_X86_64_REX_GOTPCRELX, the
path undefined weak data already took: CWeakDataViaGot, IR_LEA,
EmitWeakDataGotAddr). A library defining `int counter` and taking its
address links with `gcc -shared` without -fvisibility=hidden; the
executable's copy relocation is the object the library reads and writes,
as with gcc's (test c_fpic_default_data: `16 16 16 1 1 101` from both). A
`static`, a hidden variable and the runtime's stay PC32. Function
addresses were already fine (they linked; `fp() == get` holds).

Left: measure on systemd's libsystemd-shared.
