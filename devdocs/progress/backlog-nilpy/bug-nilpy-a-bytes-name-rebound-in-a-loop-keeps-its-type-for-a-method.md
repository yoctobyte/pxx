---
track: N
prio: 30
type: bug
blocked-by: []
summary: "A module-level name bound to bytes and then, inside a loop, to an object of a Pascal class: a method bytes has not (`d.copy()`) is a compile error, 'TPyBytes has no method copy'. Other methods and the same code outside the loop work."
---

# A bytes name rebound in a loop keeps its type for a method

```python
import zlib
d = b"abc"
print(len(d))
for w in (15, 31):
    d = zlib.decompressobj(w)
    e = d.copy()
    print(e.eof)
```

`pascal26:6: error: Nil Python: TPyBytes has no method copy`. CPython prints
`False` twice. Without the loop it compiles and is right, and in the loop
`d.decompress(..)` is right too.
