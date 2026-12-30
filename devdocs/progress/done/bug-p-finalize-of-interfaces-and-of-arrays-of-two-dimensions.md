---
prio: 60
type: bug
status: done
---

# Finalize kept interfaces alive, and emptied one element of a two-dimensional array

Fixed 2026-12-30 (Track T, recheck 74b, and a comparison with fpc).

- A record holding an interface: the reference was blanked without a release,
  so the object was never freed. An `out` record parameter goes the same way.
- `Finalize(intf)` and `Finalize(a[0], n)` on interfaces did nothing; the
  objects lived until the variable went out of scope.
- `Finalize(a)` of an array of two or more dimensions, or of rows, finalized
  its first element only: strings, records and interfaces.

Left: `Finalize(a[0], n)` where the elements are dynamic arrays. Of strings it
is refused with a message; of interfaces it does nothing, and they are
released with the variable.

Test: test/test_finalize_of_interfaces_and_of_arrays_of_two_dimensions.pas.
