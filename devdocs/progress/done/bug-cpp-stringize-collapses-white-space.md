---
title: "Preprocessor: stringizing a named parameter kept its white space as written"
status: done
owner: claude-dupwt
area: c-preprocessor
---

`#param` copied the argument's white space as written: tabs, and runs of
spaces. C 6.10.3.2 makes each run one space, with none at either end.
`#__VA_ARGS__` already did that. gcc's genmodes stringizes
`ADJUST_FLOAT_FORMAT (XF, (TARGET_128BIT_LONG_DOUBLE <newline><tabs> ? ...))`,
and its pxx build wrote the tabs into insn-modes.cc, the one difference
from the g++-built genmodes. Runs now collapse outside string and character
literals; inside them the text stays exact. Shared by C and C++.
Test: cpp17/stringize_collapses_white_space.

Not changed: a backslash outside a literal is still escaped (gcc leaves it).
