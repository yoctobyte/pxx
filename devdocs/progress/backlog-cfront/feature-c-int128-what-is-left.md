---
summary: "C: what an __int128 still cannot do: a bit-field of that type is refused, and a few back-end refusals no known program reaches"
type: feature
prio: 15
track: C
status: open
---
# What is left of __int128

- A bit-field declared `__int128` (any width) is refused: bit-fields are read and written in units of 8 bytes at most.
- The back ends refuse an operator or a conversion they have no code for. A probe of every operator and conversion, with
  every arithmetic type, on x86-64 and aarch64 reaches none of them (2027-01-02).
- `(float)u` for u above 2^128 - 2^103 is infinite, as in gcc, but `u / f` converts u to double first and stays finite.
