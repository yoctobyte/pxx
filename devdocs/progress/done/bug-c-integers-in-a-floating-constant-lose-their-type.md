---
track: C
type: bug
prio: 60
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "File-scope constants mixing integers and floats: unsigned values became negative and `_Bool b = .125` was 0."
---

# Integers in a floating constant lose their type

The float folder computed everything in double. `double d = 3ul - 133;` was
-130 and not 2^64 - 130, an integer 0 could come out as -0.0, and
`_Bool b = .125` was 0.

Replaced by one evaluator of typed values (TCNum in cparser.inc: int, unsigned,
long, unsigned long, float, double) with all of C's operators. The integer
folder still reads the integer leaves. Out-of-range casts to integers, which
are undefined, give the nearest value as gcc's folder does.

A fuzz of 250 random programs of 60 initializers against gcc leaves only
undefined conversions in struct members.

Tests: c_constant_initializers_random, c_constant_initializers_random_2.
