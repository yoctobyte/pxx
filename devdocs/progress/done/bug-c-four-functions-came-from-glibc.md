---
summary: "C: ulimit, updwtmp, gnu_get_libc_version and gnu_get_libc_release were imported from glibc (with a warning) although crtl defines them"
type: bug
prio: 40
track: C
status: done
---
# Four functions came from glibc

Their header has no source of its name, so nothing pulled the definition. Three bridge sources. The 33 <wchar.h> lines
of `tools/crtl_reachability.py` were false: the compiler pulls those by its name map, which the tool now reads too. The
declaration census passes again (`void` was taken for a function name; `__ctype_get_mb_cur_max` is now in crtl).
