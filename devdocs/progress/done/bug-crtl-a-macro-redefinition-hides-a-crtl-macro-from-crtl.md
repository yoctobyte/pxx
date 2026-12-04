---
slug: bug-crtl-a-macro-redefinition-hides-a-crtl-macro-from-crtl
track: C
prio: 50
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (umbrella-pxx-compiles-systemd)
tags: [cpreproc, crtl, systemd]
summary: "A crtl impl (glob.c) failed with `call to undeclared function: S_ISDIR` when the program's -I path had its own linux/stat.h. crtl's <sys/stat.h> includes <linux/stat.h>; systemd's uapi copy repeats S_ISDIR and S_IFMT, and that repeat, coming from a non-crtl path, cleared the macros' crtl flag. Every crtl impl pulled later then had them hidden, and the header's guard stopped them being defined again. A redefinition of a live crtl macro now keeps the flag."
---

# A redefinition made a crtl macro the program's, hidden from crtl

## Mechanism

A crtl impl pulled into a compile (CPAutoPullCrtlImpl) is preprocessed with
the program's macros hidden. Macros defined from crtl/include stay visible
(CPMFromCrtl). CPDefine set that flag again on every definition from the
path being read, so a redefinition from the program's headers turned a
crtl macro into a program macro:

1. The program includes <sys/stat.h>, crtl's, which with _GNU_SOURCE includes
   <linux/stat.h>.
2. systemd's -I has src/include/uapi/linux/stat.h, which repeats S_ISDIR
   word for word and S_IFMT as 00170000 (crtl writes 0170000).
3. Their CPMFromCrtl flags go False.
4. <glob.h> pulls glob.c. Its <sys/stat.h> is skipped by the guard (the
   guard macro is crtl's and visible), and S_ISDIR and S_IFMT are hidden.

## Fix

CPDefine: if the slot was a LIVE crtl macro (not tombstoned by #undef) and
the redefinition has the same function-ness and parameter count, the flag
stays True. C allows a live macro to be redefined only with the same body
(6.10.3p2), so it is the same macro. A program that wants its own must
#undef it first, and a tombstoned slot does not keep the flag. Text
identity was tried first and is too narrow: S_IFMT differs in spelling,
not in value.

## Result

Row c_crmacro26 (test/c_crtl_macro_redefined_by_a_program_header.c with
-Itest/c_crtl_macro_redef_inc): latest fails with `undeclared identifier
'S_IFMT'`; now it matches gcc. In the systemd census tail, the S_ISDIR (5)
and S_ISLNK (4) groups are gone.
