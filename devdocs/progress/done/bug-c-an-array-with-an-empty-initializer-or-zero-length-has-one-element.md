---
title: "C: `T a[] = { }` and `T a[0]` have one element (gcc: none)"
status: open
area: cfront
created: 2026-12-23
found-by: rainyday-2 (Nodisx busybox blkid/findfs: Runtime error 216)
---

    typedef int (*fp)(void);
    static const fp none[] = { };     sizeof none / sizeof none[0]: gcc 0, pxx 1
    int a[] = { };                    sizeof a: gcc 0, pxx 4
    int z[0];                         sizeof z: gcc 0, pxx 4
    static const int loc[] = { };     (in a function) gcc 0, pxx 4

What it breaks: busybox's volume_id_probe_all walks its probe-function
lists with `for (i = 0; i < ARRAY_SIZE(list); i++) list[i](...)`; a list whose
options are off is `{ }`, pxx gives it one NULL entry, and blkid/findfs die
calling it (Linux and Rainyday alike). rainyday-2 worked around it in the
Nodisx installer; nothing waits on this.

Where: every C declaration path forces an empty count up to 1 so the
storage is never zero bytes (cparser.inc, 2026-12-23 line numbers):
11789 (local fn-pointer array), 12743 (local array sized from the
initializer), 19248/19267 (file-scope fn-pointer array), 19770 (file-scope
`T *x[]`), 19784/19797 (file-scope flat / record / top-level count), 19813;
and an explicit `[0]` comes out 1 too. sizeof of a variable reads
Syms[si].ArrLen (cparser.inc ~5789, the sizeof walk).

Suggested shape: keep the one element of STORAGE (zero-byte symbols are
what those forcings avoid), and record per symbol that its declared length is
0 (a SymArrZero flag set at each site above, where the symbol is created);
the sizeof walk answers 0 elements for such a symbol. Then ARRAY_SIZE is 0
and loops over it run no times. A test: the five shapes above against gcc.

Also from rainyday-2, for tools/nodisx/busybox/pixix.config: the
FEATURE_VOLUMEID_* probes (EXT, FAT at least), `cpio -o` and `--install`
are off; turning on EXT and FAT makes blkid useful once this is fixed.

## Fixed 2026-12-23 (claude)

CZeroLenSym per symbol (cparser.inc): the file-scope object path, the
file-scope function-pointer path and the local path mark a declared `[0]` or
a `[] = { }` (a token peek, `{` then `}`); the sizeof walk answers 0
elements. Storage stays one element. Row c_emptyarr26 against gcc;
rainyday-2's e.c matches gcc. The busybox config items are a separate change.
