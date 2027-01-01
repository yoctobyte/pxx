---
title: Nil Python
order: 63
---

# Nil Python (`.npy`)

Nil Python is **python-ish**. It is a Python-shaped language that PXX compiles
ahead of time to native code, through the same backend as Pascal and C. It is
not a Python implementation and there is no interpreter at run time. A useful
core of everyday Python behaves as it does under CPython; outside that core,
Nil Python is **known to have plenty of issues**. If a program depends on
Python's dynamism, or on the standard library in depth, run it on CPython.

Source files may use `.npy` or `.py`; both go through the same frontend.

Every claim on this page was checked on 2026-09-24 by compiling a snippet
with the compiler at commit `8e68f024e2` (binary sha256 `b51d542b4e1f`) and,
where CPython can run the same source, comparing the output with CPython 3.14.4.

## Where it runs today

- **Desktop demos**: `examples/shell/` (a small shell, `nilsh`) and
  `examples/tk/` (GUI programs on PXX's `tkinter` facade). All twelve compile.
- **ESP32**: `examples/esp32/nilpy-*`, `adc-*`, `gpio-edge-*` and
  `monitor-s3`, for the ESP32-C3 (riscv32) and ESP32-S3 (xtensa). Each
  `main.npy` compiles to an object that ESP-IDF links; the chip runs that
  machine code, with no interpreter. All thirteen `main.npy` projects under
  `examples/esp32/` compile with pin v445 (2026-09-27), with the flags their
  `build.sh` passes. `nilpy-s3`, `nilpy-hw-s3`, `gpio-edge-s3` and `adc-s3` ran on
  a physical ESP32-S3 board; `nilpy-c3` and `nilpy-hw-c3` ran under QEMU. The
  other seven have no recorded run; they are known to compile. Each directory's `build.sh` is the recipe, and
  [ESP32 peripherals](../library/esp.md) documents the units they import.
- **Linux cross targets**: i386, aarch64, arm32 and riscv32 run Nil Python
  under QEMU, and wasm32 under wasmtime. riscv32 Linux refused it at compile
  time up to v449; v450 builds it (`d07cbfbb40`, see
  [Known issues](../reference/known-issues.md)).

## The core that works

These give CPython's output:

- **Functions**: with or without annotations, default values, `*args`,
  `**kwargs`, `lambda` closures, `global` and `nonlocal`.
- **Control flow**: `if`/`elif`/`else`, `while`, `for`, `break`/`continue`,
  `try`/`except (A, B) as e`/`finally`, `raise`, `assert`, `with`.
- **Comprehensions**: list, dict and set, with `if` filters.
- **Generators**: `yield` gives a lazy generator; a `for` loop over an infinite
  one that `break`s runs only as far as it consumed.
- **Classes**: single and multiple inheritance, `super()`, `@property` with
  `@x.setter`, `@staticmethod`, `@classmethod`, `@dataclass`, class
  attributes, attributes added to an instance after construction, and
  `getattr`/`setattr`/`hasattr`. Dunders dispatch, including `__init__`,
  `__str__`, `__repr__`, `__eq__`, `__add__`, `__len__`, `__getitem__`,
  `__call__`, `__enter__`/`__exit__`.
- **Integers** have any size, as in CPython, annotated `int` or not. Where the
  compiler can prove that a value stays within 64 bits it is a machine
  integer; everywhere else it grows when it has to. An `int` annotation does
  not limit, convert or check a value. For small targets there is
  `--native-int`: see [Integers of 64 bits](#integers-of-64-bits).
- **Values**: a
  variable rebound to a different type becomes a dynamic slot rather than an
  error; lists may hold mixed types.
- **Strings and containers**: the everyday methods of `str`, `bytes`, `list`,
  `tuple`, `dict` and `set`; slicing; unpacking; f-strings with `!r`/`!s` and
  format specs; `%` formatting and `str.format`.
- **Builtins**: `len`, `min`, `max`, `sum`, `abs`, `round`, `sorted`,
  `enumerate`, `zip`, `map`, `filter`, `any`, `all`, `isinstance`, `type`.
- **Catchable errors**: `int("abc")` raises `ValueError`, a bad index raises
  `IndexError`, a missing key raises `KeyError`.
- **Modules**: `math`, `re`, `json`, `random`, `Counter` and `deque` from
  `collections` (imported by name), `zlib` and others, each backed by a PXX unit (see [imports](#imports)).

## Known limits

Checked on 2027-01-01 against CPython 3.14.4, on x86-64, i386, arm32 and riscv32.

| What you write | CPython | Nil Python |
| --- | --- | --- |
| `a.nope()` where the class of `a` is known and no class declares `nope` | `AttributeError` at run time | compile error: `A has no method nope` |

A Pascal `array of T` that a Pascal routine returns can be indexed straight
off the call (`d.MakeArr(4)[3]`). Since v450 (`63c957f093` and
`a49f6f12c6`) it can also be passed to a Pascal array
parameter by value, `const` or open array, inline
(`d.SumV(d.MakeArr(4))`) or through a name (`a = d.MakeArr(4)`, then
`d.SumV(a)`). v449 refuses both; v448 refuses the inline call and
accepts the name. Anything else on such a name, `a[i]`, `len()`, `for`,
`print`, `b = a` or `return a`, is refused at compile time. With v448 and
earlier, indexing it, `len()` and `for` compiled and read wrong values. A Pascal `var` or `out` object
parameter needs a name that already holds an object. See
[Known issues](../reference/known-issues.md#fixed-since-v441) for what was
measured.

## Where it differs on purpose

- **It is compiled.** Imports are resolved at compile time, so
  `sys.path.insert(...)` has no effect; use `-Fu` (below).
- **`__file__` names the executable**, not a source file, and so does
  `sys.executable`. Keep data files next to the binary and find them with
  `os.path.dirname(os.path.abspath(__file__))`.
- **`exec`, `eval` and `compile` are an interpreter in the program**, with an
  explicit namespace: `exec(src, d, d)`, `eval(src, g, l)`. It runs
  functions, closures, generators, classes, exceptions, `with` and f-strings.
  A program that uses it is about 2.5 MB larger, and code run this way is much
  slower than compiled code. `exec(src)` with no namespace is a compile error,
  because compiled locals have no run-time name table to bind into.
  `eval(src)` with no namespace compiles, but sees none of the program's
  names (`NameError`). Not supported in the executed source: `match`,
  `async`, `except*`, `from x import *`, a `yield` inside a larger
  expression, and a class derived from a compiled class that is not an
  exception. An `import` there finds only what the namespace holds; importing
  another standard module works, but using it raises `ImportError`.
- **An `async for` left by `break` closes its generator at once.** CPython
  hands that to the event loop, so there the generator's `finally` runs a
  moment later. Close it yourself (`contextlib.aclosing`) where the order
  matters. The other forms of `async` and `await` behave as in CPython.
- **It accepts some things CPython rejects**, such as the quoted import below.
  Nil Python is compatible with CPython in one direction only.

## Memory in Nil Python

**Reference counting, no collector.** Every object counts the names and
containers that refer to it, and it is freed the moment that count reaches
zero. There is no garbage collector running beside the program, so there are
no pauses, and memory comes back at a predictable point. On an ESP32 that is
what keeps a long-running program's heap flat.

**When memory comes back.** The table gives what was still allocated
(`live`) just before the function returned. The function filled a list with
30 strings and then let go of it in the way shown. Measured on x86-64 with
`tools/census_at_exit.sh`: pin v445 (`caf21ac399f1`) on 2026-09-27, and pin
v446 (`ae3466a018d8`) and the compiler after it (built at `e072d579b0`,
`ccd62c91f30e`) on 2026-09-28, and pin v448 (`b2b325036c3b`) and the compiler
after it (built at `a2614fcb8b`, `5dea028059af`) later that day:

| how the list was dropped | v445 | v446 | after v446 | v448 | after v448 |
| --- | ---: | ---: | ---: | ---: | ---: |
| kept (the control) | 32 | 32 | 32 | 32 | 32 |
| `kept = None` | 32 | 1 | 1 | 1 | 1 |
| `del kept` | 32 | 32 | 32 | 32 | 1 |
| a comprehension, then `rows = None` | 32 | 32 | 1 | 1 | 1 |
| at module level, `kept = None` | 32 | 1 | 1 | 1 | 1 |

- **With v445, dropping a name frees nothing until the function returns.** A
  list or dict that a statement creates is also held by a hidden temporary of
  that statement, so `kept = None` removes only one of two references. At
  module level it is held until the program ends.
- **From v446, each statement releases its temporaries when it ends**
  (`31d314dfa8`), so `kept = None`, `kept = 5` or a new `kept = []` frees the
  old list and everything in it at once. This applies at module level too.
- **`del name` and `name = None`.** Use `name = None`. With v445 neither frees
  a local before the function returns. From v446, `name = None` does, except
  on a list built by a comprehension, which v446 still holds until the
  function returns; that is fixed after v446 (`cdd6fd3c1f`, the table's fourth
  row). `del` on a local frees nothing until the function returns in v446 to
  v448 (the third row); that is fixed after v448 (`c4f5dcf929`, in v449). On v448 and earlier, use `= None`, or return from the function to get
  that memory back.
- **Module-level temporaries.** A string built by a module-level statement,
  such as `print("n=" + str(n))` outside any function, is kept until that
  statement runs again. That is at most one string per source line and does not
  grow in a loop. Inside a function, temporaries are released when the
  statement ends.
- **A computed string on the left of `*`** (`str(i) * 2`, `"%d" % i * 2`,
  `s.upper() * 2`) leaks one string per evaluation with v445: 90 left after a
  90-pass loop. Fixed in v446 (`c64b304036`): with v446 (`ae3466a018d8`) each
  of the three leaves 1. On v445, name the string first
  (`t = str(i)` then `t * 2`), which left 1 instead of 30.

**Cycles are never freed.** Two objects that refer to each other
(`a.other = b; b.other = a`) keep each other's count above zero, and with no
collector nothing reclaims them. This is the design for this beta; CPython and
MicroPython both collect cycles. Break the cycle before letting go:

```python
class Node:
    def __init__(self):
        self.other = None

def pair():
    a = Node()
    b = Node()
    a.other = b
    b.other = a         # a cycle
    a.other = None      # break it before letting go
    a = None
    b = None            # both are freed

pair()
```

Measured with v445 and with the compiler after it: this program leaves
nothing allocated, and without the `a.other = None` line it leaves both nodes
(2 allocations).

**`gc` has nothing to collect.** From commit `c64b304036`, `import gc` runs
on the PC and compiles for the ESP32-C3 and the ESP32-S3; it has not been run
on an ESP32 for this page. It is library code, so the v445 pin compiles it from
such a tree. `gc.collect()` returns 0, and it does **not**
collect cycles. `gc.mem_free()` and `gc.mem_alloc()` report the heap:
ESP-IDF's byte-addressable heap on the ESP32, and PXX's own heap on a PC,
where `mem_free()` can be 0 in a small program. `enable()`, `disable()` and
`threshold()` change nothing, and `threshold()` returns -1. In a tree before
that commit, `import gc` does not build (`no member collect came of the
qualifier gc`); use `import 'espsys.pas' as sys` and `sys.free_heap()` on the
ESP32. Don't name your own file `gc.py` or `gc.npy`: it shadows the module.

### Measuring it

- **An exact count on the desktop.** Build with `-dPXX_ALLOC_CENSUS` and run
  it under `tools/census_at_exit.sh`. It prints `live=` (allocations not yet
  freed) at the moment the program exits. Call `sys.exit(0)` inside the
  function to count before it returns. Compare the number for one pass and for
  several: a leak grows with the passes, and a one-time cost does not.

  ```sh
  pxx -dPXX_ALLOC_CENSUS prog.npy prog
  tools/census_at_exit.sh ./prog
  ```

- **A bound in a test.** `tools/assert_no_leak.sh <label> <max-live>
  <command>` fails when a `-dPXX_ALLOC_CENSUS` program ends with more than
  `max-live` allocations live. It refuses a program that allocates too little
  to show anything (`too few to show anything`), so loop the code under test.
  Pair it with a version that leaks on purpose, to show that the check can
  fail.
- **On the ESP32, under QEMU.**
  `tools/esp_heap_soak_nilpy.sh --passes 20 nilpy-c3` runs an
  `examples/esp32` program's main loop repeatedly and prints the change in
  free heap per pass:
  `SOAK nilpy-c3 esp32c3 delta=0 passes=20 bpp=0` with v445. `--control` adds
  a deliberate 64-byte leak to each pass, to show that the soak sees one. Read
  the `SOAK` line, not the exit status.

## Integers of 64 bits

`--native-int` keeps every int of the program in 64 bits and leaves the
big-integer code out. Nothing wraps: `+`, `-`, `*`, `<<`, `**`, `int()` of a
string and the rest raise `OverflowError` when a result needs more. A literal
of more than 64 bits is a compile error. The option is off by default on every
target, and is meant for small ones.

Measured on 2027-01-01 with ESP-IDF images in Espressif's QEMU, its clock set to
count 8 ns for every instruction. So the times compare instruction counts; they
are not times of a board.

| | ESP32-C3 | with `--native-int` | ESP32-S3 | with `--native-int` |
| --- | --- | --- | --- | --- |
| whole app image | 1,865,120 bytes | 1,754,160 bytes | 2,204,304 bytes | 2,074,752 bytes |
| 2000 rounds of `t = (t + i * 3) % m` | 38.1 ms | 7.8 ms | 89.9 ms | 42.1 ms |
| 2000 calls summing into a total | 23.4 ms | 1.5 ms | 39.2 ms | 1.9 ms |
| 2000 method calls on an object | 22.0 ms | 22.0 ms | 38.3 ms | 38.3 ms |
| a sieve to 1000 | 19.2 ms | 18.5 ms | 29.5 ms | 28.6 ms |
| recursive `fib(12)` | 10.5 ms | 10.5 ms | 14.3 ms | 14.3 ms |

Static RAM is the same within 1.2 KB. Where the compiler proves that a value
stays within bounds, as in the method calls and `fib`, the option changes
nothing.

## ESP: math errors do not halt

On ESP targets the rule is that a math error must not stop the device. In the
owner's words, an embedded device *"should (try) to keep running, even if
whatever unexpected input (sensor etc) produces a math error. we should not
halt."* Desktop builds are unaffected.

On both ESP chips, `//` and `%` by zero give `0`, and `/` by zero gives an
IEEE infinity or NaN, with no `ZeroDivisionError`. That was checked with pin
v445 on 2026-09-27 under QEMU on the ESP32-C3 and the ESP32-S3: `print(a // b,
a % b)` and `print(x / y, y / y)` with `b = 0` and `y = 0.0` printed `0 0` and
`inf nan`, and the program carried on. On desktop targets `/` by
zero raises `ZeroDivisionError`, as CPython does, and so do `//` and `%` in
most shapes; some shapes stop with runtime error 200 instead (see
[Known limits](#known-limits)). The full
table, with Pascal and C, is in
[Known issues](../reference/known-issues.md#by-design-math-errors).

## Imports

A bare `import name` means a Python module (`name.py` or `name.npy`), or one of
the PXX units that carry a Python surface, such as `math`, `re`, `json` or
`zlib`. To reach a Pascal or C file, quote it and give it an alias:

```python
import 'sysutils.pas' as su
print(su.Trim("  hi  "))          # hi
```

### Finding a third-party Python package: `-Fu`

`-Fu<dir>` adds a search root. Point it at the directory that **contains** the
package:

```sh
pxx -Fu/path/to/site-packages drv.npy drv
```

Without it, `from mypkg import greet` fails with
`import: no unit named mypkg and no shim mimic_mypkg`.

### Shims: standing in for a Python package

Some package names resolve to a PXX unit named `mimic_<module>` that implements
part of that package's API. The build says so:

```
note: Python modules from the library of pxx (subsets): reportlab_lib_pagesizes
```

`--lib-warnings` prints a line for each as it is found, with the unit that
answered, and the warnings about code of the library itself.

A shim covers what PXX needed, not the package. `--no-shims` refuses every
substitution, so a build that passes with it contains no stand-in code.

The shims in pin v451, each checked with a one-line `import` on 2026-09-29:

- **Build for Linux (probed on x86-64; not checked on the ESP32 here):** `argparse`, `array`, `binascii`, `bisect`,
  `calendar`, `code`, `codecs`, `codeop`, `collections.abc`, `colorsys`, `copy`, `framebuf`,
  `gc`, `hashlib`, `heapq`, `micropython`, `mmap`, `ntpath`, `queue`, `shutil`, `six`,
  `six.moves`, `socket`, `sqlite3`, `string`, `struct`, `time`,
  `tkinter.font`, `token`, `tokenize`, `urequests`, `urllib.error`, `urllib.parse`,
  `urllib.request`, `utime`, `uuid`, `warnings`, `wave`, `weakref`,
  `xml.dom`, `xml.dom.minidom`, `xml.etree.ElementTree`, `xml.sax.saxutils`,
  `xml.sax.xmlreader`, and `reportlab.lib.colors`, `reportlab.lib.pagesizes`,
  `reportlab.lib.units`, `reportlab.lib.utils`, `reportlab.pdfbase`,
  `reportlab.pdfbase.pdfmetrics` and `reportlab.pdfgen`.
- **For the ESP32 only (refused on Linux, build for the ESP32-C3):** `esp32`, `machine`, `network`, `ssl` and `_onewire`.
  See [MicroPython code on PXX](../library/micropython.md).
- **With threads:** `threading`, `concurrent.futures` and `asyncio`. After pin v458
  the compiler turns `--threadsafe` on by itself for a program that imports
  `threading`, directly or through another module; up to that pin the flag has to
  be given. It does so by starting the compile again at the import, so giving
  `--threadsafe` yourself saves that time (12 s in place of 19 s for a three-line
  program, one measurement). The flag is still needed with `--emit-obj` and
  `--shared`, and for a compiler that runs on another host than x86-64 or aarch64
  Linux. On riscv32, the ESP32 and wasm32 the import is refused. Only programs that
  import `threading` pay for the locks: +0.4% time in a real application, up to +26%
  in a loop that does nothing but string work (x86-64, 2026-09-20). Threads run at
  the same time, so a `ProcessPoolExecutor` is a pool of threads too and shares the program's memory.
- **Added after that pin, for Linux:** `multiprocessing` (with `pool`, `connection`,
  `managers`, `shared_memory` and the other submodules) and `unicodedata`; `mmap` maps
  files for writing. Every `multiprocessing` process is a `fork()` of the running
  program, whichever start method is asked for, and `ThreadPool` uses processes too.
  `unicodedata.name()` and `lookup()` know all characters; the table of names adds
  450 KB to a program that imports `unicodedata`. `pydoc` has its text helpers
  (`getdoc`, `splitdoc`, `plain`, `stripid`) only.
- **`inspect`:** signatures (with defaults, annotations and `bind`), members,
  documentation and the `is..` tests. There is no source text or frame at run time:
  `getsource` raises `OSError` and `currentframe` answers `None`. An annotation that is
  not a class or a built-in type, such as `list[int]`, is its text.
- **`attr` and `attrs`** (after pin v457): `@define`, `@frozen`, `@attr.s` and
  `@attr.dataclass` over a class statement, with `field`/`attr.ib`, `Factory`,
  `Converter`, `validators`, `converters`, `setters`, `filters`, `fields`, `asdict`,
  `astuple` and `evolve`. The package itself writes methods as text when a program
  runs, so an installed copy is not compiled; a module `attr.py` of your own still is.
  `make_class`, `cmp_using`, `these=` and `field_transformer=` raise
  `NotImplementedError`, and `Attribute.type` is the text of an annotation that is
  not a built-in type.

Some of these have entries with an example and their limits in
[More units](../library/more-units.md).

### Python extension modules import bare

A Pascal unit that declares `{$PYEXTENSION}` and binds the cpyext runtime is a
Python extension module, the way `_json` is to CPython, so a bare `import`
reaches it. The declaration is required; binding the runtime alone does not
make a unit importable this way.

## C libraries

Nil Python can import a C header and call the library directly. A trailing
`T**` out-parameter becomes the return value, Python strings are passed as C
strings and `char*` results are copied back, and integer `#define`s become
constants.

A shim of the same name wins over a C header. `import sqlite3` therefore
reaches a small DB-API shim: `sqlite3.connect(...)` and `con.execute(...)`
work, but rows print as lists rather than tuples and `con.cursor()` does not
exist. Build with `--no-shims` to call SQLite's C API instead:

```python
import sqlite3                     # built with --no-shims
db = sqlite3_open("/tmp/users.db")
sqlite3_exec(db, "CREATE TABLE users(id INT, name TEXT);", 0, 0, 0)
```

That C route, with file-backed CRUD, is part of the test suite.

## Reporting a problem

Report it at <https://github.com/yoctobyte/pxx>. Include the smallest program
that shows it, CPython's output, PXX's output, and what `pxx --version` prints.
Expect gaps: a report is most useful when it comes from a real program rather
than a probe of an edge case.
