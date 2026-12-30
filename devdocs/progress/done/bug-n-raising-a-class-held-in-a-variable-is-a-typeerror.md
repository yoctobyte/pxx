---
slug: bug-n-raising-a-class-held-in-a-variable-is-a-typeerror
title: Raising a class that a variable holds is a TypeError
track: N
type: bug
prio: 55
status: done
owner:
created: 2026-12-30
found-by: voluptuous (raise e if self.msg is None else ..)
tags: [nilpy, exceptions]
blocked-by:
summary: "`c = KeyError; raise c` raises TypeError 'exceptions must derive from BaseException'; only a class named in the raise statement itself is made an instance of."
---

# Raising a class that a variable holds is a TypeError

```python
def a(c): raise c
a(KeyError)                      # CPython: KeyError()
raise [ValueError, KeyError][1]
raise ValueError if c else KeyError
raise self.exc_class
```

All four end in `TypeError: exceptions must derive from BaseException`
(`pyraise_check` in pylib.pas gets a class value, tag 11 or 13).

The instance has to be made with the call of a value without arguments,
`pyvar_callv0` of pyeval. A program that raises a variant would then keep the
whole callable dispatch (about 300 KB on the ESP32), also where it only does
`raise err` with an instance. So the call needs what the defaultdict factory
has (`DceCondLite` in dce.inc, `pyvar_callv0Lite`): dropped when no routine that
makes a class value is in the image.

## Log
- 2026-12-30 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
