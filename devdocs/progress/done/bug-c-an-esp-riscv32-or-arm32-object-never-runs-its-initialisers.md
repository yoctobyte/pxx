---
slug: bug-c-an-esp-riscv32-or-arm32-object-never-runs-its-initialisers
track: C
prio: 75
type: bug
status: done
created: 2026-12-30
summary: "In a C object without main for ESP32-C3, ESP32-S3 (IDF), riscv32 or arm32, int gi = 5 read 0 and constructors never ran, silently."
---

# ESP, riscv32 and arm32: globals of an object without main were zero

pxx fills most initialised C globals at run time, at the top of `main`. An object without a
`main` has nowhere to do that. x86-64, i386, aarch64 and hosted xtensa objects get a
`.init_array` entry for it; ESP-IDF, riscv32 and arm32 objects got nothing, and no message:
`int gi = 5;` read 0 from the other object, string tables were nil, and
`__attribute__((constructor))` functions never ran. IDF's start-up walks `.init_array` before
`app_main`.

They have the entry now (`.ctors` on ESP32 and ESP32-S3, which is what IDF's linker scripts for
the Xtensa chips collect; `.init_array` elsewhere). It calls one initialiser procedure with a frame of its own. An
ESP object that has its own `app_main` and no constructors is unchanged: it initialises at
the top of `app_main` as before.

Checked under ESP-IDF in Espressif's QEMU: two-object C apps on the C3 and the S3, also with
gcc's object as the variadic callee.

Test: `tools/c_objects_cross.sh` (`test/c_objects_initialised_globals_{a,b}.c`).
