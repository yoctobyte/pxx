---
prio: 50
type: bug
status: done
---

# C: the last declarations of a file could be skipped

Found and fixed 2026-12-29 (batch 236), by the semicolon check on four Linux
files. Pass 1 skips tokens from userTokEnd on as another unit's. Splitting
`extern int a, b;` (CSplitDeclarators) and expanding a function typedef insert
tokens and did not move that limit, so the file's own last tokens were skipped:
a false _Static_assert there compiled. InsertTokens and RemoveTokens now keep
the limit (CMainTokEnd).

Test: c_end_of_file_after_split_declarations.
