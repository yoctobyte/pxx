---
title: PXX — a self-hosting Pascal compiler
order: 0
---

# PXX

PXX is a **from-scratch**, self-hosting Pascal-dialect compiler. It is **its own
linker** — it emits final Linux ELF executables directly, with no external
assembler or linker in the path — and it compiles itself. Everything down to the
runtime and the ELF bytes is its own code, no toolchain dependencies.

> PXX is early experimental software. Do not use programs compiled by PXX for
> security-sensitive, safety-sensitive, financial, legal, medical, or public
> network-facing work.

> **Looking for sponsors.** Active development is paused after the first beta,
> `0.1` "Blaise" (September 2026). We are looking for sponsors to continue it:
> memory-leak hardening across every target, Nil Python maturity, and more
> platforms. If you or your organisation would fund that, open an issue at
> <https://github.com/yoctobyte/pxx/issues> titled "Sponsorship".

[Dive](./dive/) is a single-page technical overview of the project, for
readers who want the substance without browsing the rest of this
documentation first.

## Highlights

- **Flagship: the ESP32, in Pascal and in Python.** Pascal and Nil Python
  (Python written the MicroPython way, compiled ahead of time, with no
  interpreter on the chip) compile to native code for the ESP32-S3, ESP32-C3
  and classic ESP32, as an ESP-IDF component. The examples have run on all three
  chips on physical boards. Nil Python gets MicroPython's module names
  (`machine`, `network`, `urequests`, `ssl`), and micropython-lib's own `umqtt` compiles unchanged; an ESP32-C3 has joined
  Wi-Fi and made HTTPS requests with a checked certificate, and memory stays
  level over long network soaks. `./espide.sh` detects the chip, builds, flashes
  and monitors. See [ESP32](./targets/esp32.md) and
  [MicroPython code on PXX](./library/micropython.md).
- **Self-hosting.** The compiler is written in its own dialect and reproduces
  itself byte-for-byte.
- **Multiple targets.** x86-64 (native) plus i386, aarch64, arm32, riscv32 and
  wasm32 cross targets, and ESP32 (xtensa / riscv32).
- **Multiple frontends.** Pascal is primary, but the same backend also compiles
  C, a Python-like dialect (Nil Python), and its own assembly-source frontend —
  see [Targets](./targets/). [C++17](./targets/cpp.md) is experimental, and
  already compiles gcc 15.2.
- **Zero-dependency output by default.** Programs link no libc and carry no
  `DT_NEEDED` entries — a static ELF whose only runtime dependency is the Linux
  kernel. That holds for every frontend except the experimental C++ one, which
  links libstdc++, with no flag to remember.
- **Imports cross language lines without wrappers.** One backend, one symbol
  table, one import resolver: Nil Python can call SQLite straight from the
  system's C header, Pascal can `uses` a plain `.h`, and no FFI declarations,
  IDL, or generated bindings are involved. Libraries can be linked from the
  system or compiled in from source — the latter keeps the binary
  dependency-free.
- **Own RTL.** A from-scratch runtime and standard library with FPC-style naming.
- **Debug info.** `-g` emits DWARF (line tables, function/frame info, locals,
  types) on all four Linux targets — step, breakpoint, and backtrace under gdb.
- **Modern Pascal surface.** Classes, interfaces, generics, properties (including
  indexed/default), managed strings, dynamic arrays, exceptions, and more.
- **More than "just an executable."** Besides a normal linked binary, PXX can
  also emit a relocatable object (`--emit-obj`, `.o`) for linking with other
  toolchains — on `x86-64`, `i386`, `aarch64`, `arm32`, `riscv32` and `xtensa` for compiled
  sources, and on x86-64 for assembly sources — and an ET_DYN shared library
  (`--shared`, `.so`) on x86-64, for compiled sources as well as the
  assembly-source frontend. The
  [command-line reference](./reference/cli.md) has the exact target and
  source-kind rules.
- **It builds a bootable system.** PXX compiles BusyBox — a 19-applet
  configuration including the `ash` shell, byte-identical to a GCC build of the
  same sources across a 132-case differential — and links it with no C library.
  [A minimal Linux system](./examples/minimal-linux-system.md) is a bootable
  BIOS+EFI ISO carrying a stock Linux kernel, that shell, and the PXX compiler,
  with nothing else on it.

## Where to go next

- [Dive](./dive/) — a single-page technical overview.
- [Install](./install/) — set up the pinned compiler and `pxx` wrapper.
- [Getting started](./getting-started/) — compile and run your first program.
- [Nil Python on the desktop](./getting-started/nil-python-desktop.md) — Python compiled to a static Linux program: classes, files, json, calling Pascal.
- [Features](./features/) — what PXX can do today.
- [Language](./language/) — Pascal basics, the PXX dialect, and FPC
  compatibility notes.
- [Targets](./targets/) — native, cross, ESP32, and cross-language output.
- [Standard library](./library/) — the RTL and PCL units.
- [Examples](./examples/) — demo programs included in the checkout, and
  [a minimal bootable Linux system](./examples/minimal-linux-system.md).
- [Reference](./reference/) — command line, configuration, limits, and glossary.
- [Known issues in beta 0.1](./reference/known-issues.md) — what is wrong
  in the current pin, and the workarounds.
- [Reporting bugs](./reference/reporting-bugs.md) — what to check first, what to put in a report, and how to make a small reproducer.

> These docs are published at <https://pxxc.org> directly from the project's git
> repository, <https://github.com/yoctobyte/pxx>. Found a mistake? The source
> lives in `docs/` — edits there flow to the site.
