---
track: C
type: perf
prio: 40
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "strnlen, strncmp, strcpy, stpcpy, strcat, strchr, strrchr, strchrnul, memrchr and rawmemchr went one byte at a time; on x86-64 and aarch64 they go by aligned words now."
---

# More crtl string functions by words

Follows perf-crtl-string-scans-went-one-byte-at-a-time (strlen, strcmp,
memchr). Same method: aligned eight-byte reads, which never cross into a page
the caller could not read; copies are strlen and memcpy. The 32-bit targets
keep the byte loops, for their size.

Still byte loops: memccpy, strspn, strcspn, strstr, memmem, strncpy, strncat,
and strcmp and strncmp of strings aligned differently.

Test: c_crtl_string_scans_2 (808,900 checks, also run by hand on aarch64 and
i386).
