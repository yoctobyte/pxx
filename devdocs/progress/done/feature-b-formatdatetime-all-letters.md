---
summary: "FormatDateTime: ddd to dddddd, mmm, mmmm, c, t, tt, f, am/pm, and m after h"
type: bug
prio: 35
track: B
---

# FormatDateTime: ddd to dddddd, mmm, mmmm, c, t, tt, f, am/pm, and m after h

**Status: fixed 2026-12-24 (dupwt).** Month and day names, the named formats and the 12-hour clock were printed as plain
numbers or letters. Checked letter by letter against fpc 3.2.2.

Test: test_formatdatetime_letters_and_inherited_brackets.
