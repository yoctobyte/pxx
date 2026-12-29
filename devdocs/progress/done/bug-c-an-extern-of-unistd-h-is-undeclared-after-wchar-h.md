---
summary: "C: `optind undeclared` after <wchar.h> and <unistd.h>"
type: bug
prio: 50
track: C
---

# C: `optind undeclared` after <wchar.h> and <unistd.h>

**Status: done 2026-12-29 (dupwt).** In the block of crtl sources appended for prototypes, tokens after a nested .c counted as the user source, so a header extern read there looked declared after main. CInsertTokModuleRange now keeps them in the block. Seen with the new <wchar.h> only.
