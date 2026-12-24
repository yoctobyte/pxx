# A --freestanding C object carries crtl's atexit statics

Found 2026-12-24 (pxx2) in Rainyday's aarch64 dtb.o: its .bss starts with
`__pxx_crtl_static.gAtExitFns`, `gAtExitCap` and `gAtExitCount` (0x6c8..0x6d8),
1.7 KiB before the unit's own `boot`. A freestanding object should hold only
what its source defines: every kernel unit pays the bytes, and the names are
crtl's, in a program that links no crtl.

Reproduce: `pxx --target=aarch64 --emit-obj --freestanding` on any C file,
`readelf -sW` the object, look for `__pxx_crtl_static`. Check x86-64 too.

Same family (Rainyday ports, 2026-12-24): efi_stub.o's .rela.data has
ABS64 entries for Pascal runtime names (TInterfacedObject.*,
__pxxTObjectDestroy), so a C object compiled --freestanding still carries
the builtin RTL's class tables. Harmless while nothing uses them; a
freestanding unit should not carry them.
