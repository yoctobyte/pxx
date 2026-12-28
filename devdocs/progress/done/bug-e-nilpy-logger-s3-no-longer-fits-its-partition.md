---
track: E
prio: 60
type: bug
status: done
owner: ""
created: 2026-12-28
found-by: docs review
blocked-by: []
tags: [esp32, nilpy, size]
summary: "examples/esp32/nilpy-logger-s3 at cbad90b45d gives an image of 0x452e40 bytes for a factory partition of 0x3c0000: 0x92e40 too large, and ESP-IDF stops the build. v456 cannot compile it either, so today no compiler builds this example."
---

# `nilpy-logger-s3` and `nilpy-station-s3` no longer fit their partition

```
cd examples/esp32/nilpy-logger-s3
PXX=<repo>/compiler/pascal26 ./build.sh
Error: app partition is too small for binary pxx_nilpy_logger_s3.bin size 0x452e40:
  - Part 'factory' 0/0 @ 0x10000 size 0x3c0000 (overflow 0x92e40)
```

`nilpy-station-s3` does not fit either: 0x3e5400 bytes for 0x3c0000. `monitor-s3`
fits, with 21% free (0x2f6dc0).

ESP-IDF v6.0.1. v456 stops earlier, at "cannot override ToString:
--compact-classes reserves no root VMT slots".

The Python examples grew between v456 and this commit (code in the object):

| example | v456 | cbad90b45d |
| --- | ---: | ---: |
| nilpy-s3 | 1.05 MB | 2.60 MB |
| nilpy-c3 | 0.67 MB | 1.52 MB |
| nilpy-hw-s3 | 1.13 MB | 1.85 MB |

`PXX_EXTRA_FLAGS=--dce` gives the same size.

Related: `backlog-umbrella/umbrella-an-esp32-image-is-as-small-as-it-can-be.md`,
`unfinished/feature-a-unreferenced-class-rtti-keeps-every-method-alive.md`.

## Log
- 2026-12-28 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.

## Resolution (2026-12-28)

What nobody names leaves the program: the method rows of the run-time library's
own classes, and the attribute lookup that reached all of them for an untyped
`x.name`. Long calls on xtensa share the literal with the callee's address.
ESP-IDF v6.0.1: logger image 0x33e1d0 (14% free), station 0x2ee000 (22% free),
nilpy-s3 0x14a740 (66% free, runs in QEMU).
