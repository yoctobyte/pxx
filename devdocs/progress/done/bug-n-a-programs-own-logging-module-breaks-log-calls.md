---
track: N
prio: 60
type: bug
status: done
owner: ""
created: 2026-12-28
found-by: docs review (tools/mpy_driver_census.sh, ina219)
blocked-by: []
tags: [nilpy, imports, logging, regression]
summary: "PySubLogPlaces rewrites `log.info(..)` to `_pxxlogm._at(..)` with `import logging as _pxxlogm`. When the program has its own logging.py that import binds to it, and the build stops: no member _at. v456 builds the program. It also stops the MicroPython driver ina219."
---

# A program's own `logging` module breaks `log.info(..)`

`logging.py`, next to the program:

```python
class Logger:
    def info(self, msg, *args):
        print("mine:", msg % args)
def getLogger(name):
    return Logger()
```

`m.npy`:

```python
import logging
log = logging.getLogger("x")
log.info("n=%d", 3)
```

CPython and v456 print `mine: n=3`. The compiler at cbad90b45d:

```
pascal26:3: error: no member _at came of the qualifier _pxxlogm
```

`PySubLogPlaces` (`compiler/pysub.inc`) adds `import logging as _pxxlogm`, and the
program's own file wins that import, as it should. The rewrite should not happen
then, or the helper should come from a module the program cannot shadow.

This is also why `tools/mpy_driver_census.sh` gives 14 of 16 and not 15: ina219
comes with micropython-lib's `logging.py`.

## Log
- 2026-12-28 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.

## Resolution (2026-12-28)

The passes for the standard module leave a program's own `logging.py` alone.
Test: test/nilpy_ownlog.
