---
track: N
prio: 40
type: bug
status: done
owner: ""
created: 2026-12-28
found-by: writing the reference pages of the Python modules
blocked-by: []
tags: [nilpy, tkinter, imports]
summary: "from tkinter import font compiles, and then font.Font is refused; import tkinter.font as font works."
---

# `from tkinter import font` does not bind the submodule

```python
import tkinter
from tkinter import font
f = font.Font(family="Helvetica", size=14)
```

```
pascal26:3: error: no member Font came of the qualifier font
```

(master 73c375b154.) `import tkinter.font as font` followed by the same line
compiles and works. The `from` form is the usual one in tkinter programs. The
import itself is accepted, so the message points at the wrong line.

## Log
- 2026-12-30 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
