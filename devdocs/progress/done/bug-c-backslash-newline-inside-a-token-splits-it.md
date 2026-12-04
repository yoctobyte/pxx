---
slug: bug-c-backslash-newline-inside-a-token-splits-it
track: C
prio: 50
type: bug
status: done
found: 2026-11-28
closed: 2026-12-03
found-by: pxx2 (while writing the __LINE__ repro)
owner: pxx2
summary: "A backslash-newline in the middle of an identifier (`ma\\<newline>in`, `__LINE\\<newline>__`) was not removed before tokenizing, so the identifier split in two and the unit was refused (`near: ma >>> in`). CPReadLine now deletes every backslash-newline as phase 2 does, inside strings and character constants too, and a `//` comment continues across one. Each splice is recorded in the join line map, so `__LINE__` is the physical line its token starts on. Test cfbsnl against gcc."
---

# A backslash-newline inside a token splits it

```c
int ma\
in(void) { int a\
b = 3; return a\
b; }
```

gcc: compiles, exits 3. pxx was refusing it with `near:  ma >>> in`.

## Cause

CPReadLine replaced an out-of-string backslash-newline with a space, so the
token was split in two. Inside a string or character constant the escape copy
kept the backslash and the raw newline. A `//` comment stopped at the newline
even when a backslash came before it.

## Fix (cpreproc.inc)

- **Phase-2 removal.** CPReadLine deletes the pair wherever it occurs,
  without adding a space, and counts the physical line. A directive's
  continuation needs no space of its own either: gcc also joins
  `#define X a\<newline>b` to `ab`.
- **`//` continuation.** A backslash-newline continues a `//` comment onto
  the next line.
- **Line numbers.** CPReadLine records each splice's offset (CPSplOff). The
  join map (CPJoinResetRead, and CPJoinAppend for parenthesis-joined lines)
  gives the text after a splice its own physical line, and CPStmtLine is the
  line the statement started on. So `__LINE__` written as `__LI\<newline>NE__`
  is the line where the `__LI` token starts, as in gcc. Before this, it
  reported the logical line's last line.

## Test

`test/c_backslash_newline_inside_a_token.c` covers:
- splices in identifiers, a number, a string, a character constant and
  `__LINE__`;
- a spliced `#define` body;
- a continued `//` comment;
- a spliced `__LINE__` in a multi-line macro call.

Row cfbsnl in test-core compares it with gcc. The frozen compiler refuses it.
