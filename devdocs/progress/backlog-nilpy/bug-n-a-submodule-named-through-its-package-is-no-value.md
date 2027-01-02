---
slug: bug-n-a-submodule-named-through-its-package-is-no-value
title: "`x = pkg.sub` (the module itself as a value) does not compile"
track: N
type: bug
prio: 35
status: backlog
owner:
created: 2027-01-02
found-by: pxx nilpy
tags: [nilpy, import]
blocked-by: []
summary: "pkg.sub.name works; pkg.sub alone as a value is refused, also after import pkg.sub"
---

```python
import pkg.sub        # or: import pkg, where pkg/__init__ has `from . import sub`
x = pkg.sub           # error: no member sub came of the qualifier pkg
print(x.K)
print(getattr(pkg.sub, "K"))   # the same error
```

CPython prints both. `import pkg.sub as x` and `from pkg import sub` work, and so
do `pkg.sub.K`, `pkg.sub.f()` and `pkg.sub.Cls`. Seen on x86-64, master 4c35f1232a.
Modules as values are PySubModValues / PySubWholeMod in compiler/pysub.inc.
