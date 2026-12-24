---
title: Standard library
order: 50
---

# Standard library

PXX ships its own runtime (RTL) and component library (PCL), written from scratch
with FPC-style naming. This section documents the units a program can `uses`.

The `pxx` wrapper created by `install.sh` adds the bundled library roots, so most
programs can use these units without passing extra `-Fu` flags.

## Core units

| Unit | Area |
| --- | --- |
| [`sysutils`](./sysutils.md) | Standard utilities, including string conversions, formatting, file paths, and memory helpers. |
| [`classes` & `streams`](./core.md) | Object, list, and stream infrastructure (lists, string lists, memory streams) for FPC-style code. |
| [`textfile`](./file-io.md) | Pascal file I/O — text files (`Text`, `WriteLn`, `ReadLn`) and record files (`file of T`, `Seek`, `FileSize`), including the standard `Input`/`Output` files, `Flush`, and `Erase`. |
| `strings` | Classic NUL-terminated `PChar` routines (`StrLen`, `StrPos`, `StrComp`, …). |
| [`strutils`](./more-units.md#strutils-fpcs-string-helpers-in-part) | 26 of FPC's `StrUtils` routines. |
| [`dateutils`](./more-units.md#dateutils-fpcs-date-helpers-in-part) | 7 of FPC's `DateUtils` routines. |
| [`collections`](./more-units.md#collections-a-generic-list) | A small generic list, `TList<T>`. |
| [`contnrs`](./more-units.md#contnrs-object-lists) | FPC's `TFPObjectList` and `TFPHashObjectList`. |
| [`regex`](./more-units.md#regex-regular-expressions-for-pascal) | Regular expressions with Python's syntax. |
| `math` | Numeric helpers. |
| [`ucomplex`](./math-and-rtti.md#ucomplex-complex-numbers) | Complex numbers with the FPC `ucomplex` API and operator overloads. |
| [`vecmath`](./math-and-rtti.md#vecmath-vectors-and-matrices) | 2/3/4-component vectors and matrices (`TVec3`, `TMat4`, …) with operator overloads. |
| [`bignum`](./more-units.md#bignum-arbitrary-precision-integers) | Arbitrary-precision integers with operator overloads. |
| [`typinfo`](./math-and-rtti.md#typinfo-properties-by-name) | Published properties read and written by name, with FPC's routine names. |

Several language features also have runtime support in the default environment:
managed strings, dynamic arrays, exceptions, interfaces, classes, RTTI, and file
I/O are available without importing a unit just to initialize the runtime.

Common FPC `System` routines are likewise available with no `uses` clause,
including `Move`, `FillChar`, `CompareByte`, `UpCase`, `Pos`, `Copy`, `Insert`,
`Delete`, `Str`, `Val`, `Abs`, `Sqr`, `Random`, `Randomize`, `RandSeed`,
`HexStr`, `Lo`, `Hi`, `Swap`, `RunError`, and `UniqueString`. A declaration of
the same name in your program shadows the built-in version.

Since pin v449 these also take FPC's other forms: `Copy(s, index)` (to the
end of the string, also with `SysUtils` in scope), `Pos(sub, s, offset)`,
`UpCase` of a string, and `Space(n)`. Measured 2026-09-28 with v449 (sha256
`0ded1e5d04c8`), with and without `uses SysUtils`: `Copy('abcdef', 3)` is
`cdef`, `Pos('b', 'abcabc', 3)` is `5` (an offset below 1 or past the end
gives `0`), `UpCase('mixed Case')` is `MIXED CASE`, and `Length(Space(258))`
is `2`, because FPC's parameter is a `Byte`. FPC 3.2.2 prints the same. With
v448 and `uses SysUtils`, `Copy(s, index)` and `Pos(sub, s, offset)` are
refused.

## Data and formats

| Unit | Area |
| --- | --- |
| [`json`](./json.md) | JSON parser / serializer support. |
| [`httpjson`](./more-units.md#httpjson-json-over-http) | Fetch and post JSON over HTTP. |
| [`base64`](./more-units.md#base64-encoding-bytes-as-text) | Base64 encoding and decoding, for Pascal and Nil Python. |
| [`png` / `image`](./more-units.md#png-and-image-reading-and-writing-png-files) | PNG decoding of every non-interlaced colour type and bit depth, and encoding as 8-bit RGBA, plus a simple RGBA bitmap type. No compression library is needed. |
| [`zlib`](./more-units.md#zlib-deflate-and-inflate) | Deflate compression and decompression, from Pascal and as Nil Python's `zlib` module. |

## Networking and async

| Unit | Area |
| --- | --- |
| [`http`](./networking.md) | HTTP/1.1 client with redirects, chunked responses, pooling, and TLS backend support. |
| `net` / `sockets` | Lower-level networking primitives. |
| [`dns`, `dns_async`, `dns_libc`](./dns.md) | Host names to IPv4 and IPv6 addresses: PXX's own resolver by default, systemd-resolved or the C library by choice, and a form for coroutines. |
| [`scheduler` & `coroutine`](./async.md) | Coroutine reactor, cooperative scheduling, and async networking support. |
| [`palthreadobj`, `palparallel`](./concurrency.md) | OS-level threads (`TThread`) and the `parallel for` worker pool. |
| [`tls`, `tls_openssl`](./networking.md#https) | TLS backend interface and OpenSSL-backed implementation: HTTPS clients and servers. |

## Crypto and checksums

| Unit | Area |
| --- | --- |
| [`sha256`, `sha512`, `hashing`](./more-units.md#hashing-sha256-and-sha512-checksums-and-digests) | SHA-256, SHA-512, HMAC-SHA256, HKDF, CRC32 and Adler32. |
| [`random`](./more-units.md#random-seeded-generators) | Seeded xoshiro256** generators and OS entropy. |
| [`aesgcm`, `chacha20poly1305`](./crypto.md#encrypting-aesgcm-and-chacha20poly1305) | AES-128-GCM and ChaCha20-Poly1305 authenticated encryption. |
| [`x25519`, `ecdsa_p256`, `ed25519`, `rsa`, `x509`](./crypto.md) | Key agreement, P-256 signing, signature checks, and reading and checking certificates. No side-channel claim: see the page. |
| `tls13_*` | Native TLS 1.3 handshake/key/record work in progress. |

## Terminal, UI, and PCL

| Unit | Area |
| --- | --- |
| [`ansiterm`, `ansirender`, `screen`, `lineedit`, `menu`](./terminal-ui.md) | Terminal UI helpers. |
| [`forms`, `controls`, `stdctrls`, `extctrls`, `comctrls`, `dialogs`, `menus`](./pcl.md) | PCL: GUI programs in Pascal, Lazarus-style forms and controls over GTK 3. |
| [`graphics`, `glarea`](./pcl.md#what-works), `gtk3`, `gtk3widgets` | Cairo drawing and an OpenGL area for PCL forms; the GTK 3 binding and widgetset underneath. |
| [`tkinter`](./tkinter.md) | GUI programs in Nil Python, over the system's Tcl/Tk 8.6. |

## Python modules for Nil Python

Some units are written to be a Python module of the same name, and a `.npy`
program reaches them with `import`. The ones below have entries of their own.

| Module | Area |
| --- | --- |
| [`atexit`](./system-units.md#atexit-running-code-when-the-program-ends) | Functions to run when the program ends. |
| [`configparser`](./more-units.md#configparser-ini-files) | INI settings files. |
| [`pathlib`](./more-units.md#pathlib-paths-as-objects) | Paths as objects. |
| [`urllib.parse`](./more-units.md#urllibparse-splitting-a-url) | Splitting and quoting URLs. |
| [`sqlite3`](./more-units.md#sqlite3-the-db-api-over-the-system-library) | SQLite through Python's DB-API. |
| [`tempfile`](./more-units.md#tempfile-temporary-files-and-directories) | Temporary files and directories. |
| [`zlib`](./more-units.md#zlib-deflate-and-inflate) | Deflate, `crc32` and `adler32`. |
| [`base64`](./more-units.md#base64-encoding-bytes-as-text) | `b64encode` and `b64decode`. |
| [`re`](./more-units.md#re-regular-expressions-for-nil-python) | Regular expressions. |
| [`tomllib`](./more-units.md#tomllib-for-nil-python) | Reading TOML. |
| [`unittest`](./more-units.md#unittest-for-nil-python) | Unit tests. |
| [`zlib`, `gzip`](./more-units.md#zlib-and-gzip-for-nil-python) | Compression, gzip files. |
| [`shutil`, `zipfile`](./more-units.md#shutil-and-zipfile-for-nil-python) | Copying and removing trees, ZIP archives. |
| `fnmatch` | Shell patterns on names (`fnmatch`, `filter`, `translate`). |
| [`decimal`, `difflib`](./more-units.md#decimal-and-difflib-for-nil-python) | Decimal arithmetic, comparing sequences and texts. |
| [`fractions`, `graphlib`, `platform`, `termios`, `tty`, `fcntl`, `getpass`](./more-units.md#fractions-graphlib-platform-and-the-terminal-modules-for-nil-python) | Exact fractions, ordering a graph, the system, the terminal. |
| [`random`](./more-units.md#random-for-nil-python) | Random numbers and distributions, with CPython's sequence for a seed. |
| [`collections`](./more-units.md#collections-counter-and-deque) | `Counter` and `deque`. |
| [`html`](./more-units.md#html-escaping-text-for-html) | `escape` and `unescape`. |
| [`html.parser`](./more-units.md#htmlparser-reading-html) | Reading HTML with your own handlers. |
| `textwrap`, `getopt`, `sched`, `errno` | Wrapping and indenting text, options as C's getopt reads them, planned calls, error numbers. |
| `select`, `selectors` | Waiting for descriptors with `select`, `poll` and `epoll`. |
| `resource` | Time and memory used, and limits. |
| `webbrowser` | Showing a page in the user's browser. |
| [`pickle`, `copyreg`](./more-units.md#pickle-for-nil-python) | Objects as bytes, in CPython's format. |
| `shelve`, `dbm`, `dbm.dumb` | A dictionary kept in files. Files are of the `dbm.dumb` kind, which CPython reads too. |
| `argparse` | Command lines, as in CPython 3.14: groups, subcommands, parents, own actions and help formatters. Without colour. |
| `string` | The constants, `capwords`, `Template` and `Formatter`. A `Template` subclass's own `pattern` is not used. |
| `array`, `struct`, `uuid` | Arrays of numbers, values as bytes in every format CPython has, and UUIDs of versions 1 and 3 to 8. |
| [`zoneinfo`](./more-units.md#zoneinfo-and-socketserver-for-nil-python) | Time zones for `datetime`, from the system's zone files. |
| [`socketserver`](./more-units.md#zoneinfo-and-socketserver-for-nil-python) | TCP and UDP servers with a handler class. |
| [`signal`](./more-units.md#signal-for-nil-python) | Signal handlers, timers and masks; Ctrl-C as `KeyboardInterrupt`. |
| `locale` | Number and money formats of the `C` and `en_US` locales; other locales can be selected and format as `C` does. |
| [`plistlib`, `netrc`](./more-units.md#plistlib-and-netrc-two-file-formats) | Property lists; `.netrc` files. |
| [`markdown`](./more-units.md#markdown-readme-shaped-markdown-to-html) | A subset of Markdown to HTML. |
| [`subprocess`](./more-units.md#subprocess-running-other-programs) | Running other programs. |

The rest are listed under [Nil Python: Shims](../targets/nil-python.md#shims-standing-in-for-a-python-package).

## Platform units

The wrapper installs the POSIX platform backend by default. Cross and embedded
flows may pass an explicit platform root when a helper asks for it, for example
an ESP backend path in an ESP32 object build.

| Unit | Description |
| --- | --- |
| [System units](./system-units.md) | `signals` (Unix signal handlers), `syncobjs` (`TCriticalSection`), `dynlibs` (loading a `.so` at run time) and `bitset` (a bit array), with FPC's names. |
| [ESP32 peripherals](./esp.md) | `espgpio`, `espuart`, `espadc`, `esppwm`, `espi2c`, `espspi`, `espnvs`, `esptimer`, `espsys` and `interrupts`: pins, serial, analog input, PWM, I2C, SPI, stored settings and timers on the ESP32, from Pascal and Nil Python. |
| [MicroPython code on pxx](./micropython.md) | `machine` (`Pin`, `I2C`, `SPI`, `RTC`), `framebuf`, `micropython.const` and MicroPython's `time` names on the ESP32, so published MicroPython drivers compile unchanged; how to fetch and measure real drivers. |

For project-local units, pass additional roots with `-Fu`:

```sh
./pxx -Fusrc app.pas app
```

## Status

The library is still young. Treat these pages as the user-facing map of what is
intended to be usable from applications; if a documented call fails on the pinned
compiler, that is either a docs bug or a compiler/library regression worth filing
as a progress ticket.
