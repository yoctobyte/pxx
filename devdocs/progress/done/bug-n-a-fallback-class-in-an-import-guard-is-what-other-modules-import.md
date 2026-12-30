---
slug: bug-n-a-fallback-class-in-an-import-guard-is-what-other-modules-import
title: "A fallback class in an import guard is what other modules import"
track: N
type: bug
prio: 50
status: done
owner:
created: 2026-12-30
found-by: library probes (boltons)
tags: [nilpy, imports, classes]
blocked-by:
summary: "from compat import OrderedDict gives the unread fallback class of compat's try/except ImportError instead of the imported one"
---

`compat.py`:

    try:
        from collections import OrderedDict
    except ImportError:
        class OrderedDict:
            pass

`from compat import OrderedDict; OrderedDict(a=1)` in another module is refused:
"OrderedDict has no parameter named 'a'". In `compat` itself it is right.

The class in the handler is renamed (`OrderedDict__pxxc1`) and keeps the row
that PyRegisterClassShells made, although its body is never read; `collections`'
class leaves no alias row in `compat`. `UClsForward` does not tell a class that
was read from one that was not: it stays True for both. A fix needs a mark for
"read" (set where PyParseClass takes the row) and an alias row for the import.

## Log
- 2026-12-30 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
