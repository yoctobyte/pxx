# check_test_wiring misses units two levels down, `uses` not at a line start, quoted imports and computed runner names

Track T tool (tools/check_test_wiring.py). Found 2 Jan 2027 while clearing the
tools-devtest red (test_wiring_gate_devtest.py reported 37 test files that no
rule runs). Not patched here, because the tool is Track T's. 33 of the 37 are
listed in test/UNWIRED.txt for now, each with the wired test or runner that
reaches it (commit "tests: two dropped C tests run again; every unwired test
file is wired or explained").

## Blind spots

1. `uses_re = r"^\s*uses\s+([^;]+);"` with re.M reads `uses` only at a line
   start. A one-line program such as
   `program qg; {$mode objfpc} uses condunit5, condunit3; ...`
   (test/test_conditionals_of_a_unit_see_only_its_units.pas) imports nothing
   as far as the checker can tell.
2. consumed_by() follows imports once, in list order, from files already
   wired. A unit used by a unit of a wired test (condunit4 under condunit3,
   cycleinner under cyclemiddle, the *base units under genericnesteduser,
   generictreeuser, ownnames1, ownnames3) is reported as unwired.
3. NilPy's quoted-path import `import 'pystar_only_method.pas' as w` is not
   read (py_re takes only identifiers).
4. Runners that build names: shell brace expansion in
   tools/c_objects_cross.sh (`test/c_objects_{struct_abi,...}_a.c`),
   `<prefix>_caller.c` / `<prefix>_callee.c` in tools/c_vector_abi_mixed.sh,
   and Makefile `for f in link_eh_frame_set link_eh_frame_set_b` /
   `for t in c_aligned_local ... c_a64_stack_float_argument` loops.

## A fix that was tried (locally, then reverted)

- (1): match `\buses\s+([^;]+);` anywhere, after blanking Pascal comments
  (`{...}`, `(*...*)`, `//...`) so that prose does not count as an import.
- (2): run the import pass to a fixed point: repeat it over every file that
  is wired or reached and not yet followed, until nothing new is reached.

Result: 37 reported went to 23. The 23 left were all real (the 4 classes of
runner-built names above, the two obsolete vector-refusal tests, and two C
tests that an unrelated batch had dropped from the Makefile). The checker's
other two guards stayed green.

## UNWIRED.txt entries that go stale once (1) and (2) are fixed

condunit3, condunit4, condunit5, cycleouter, cyclemiddle, cycleinner,
genericmap3, genericnestedbase, generictreebase, ownnames2, ownnames4,
unit_generic_elsewhere, uown_math_names, uown_math_names2 (14). The checker
then reports them as STALE, and they should be removed. Fixing (3) makes
pystar_only_method stale as well. The 18 runner-built entries (4) stay
unless the checker learns those patterns.

## Why it matters

Two real gaps were hidden in this noise. cchar_escapes_b78.c and
csizeof_deref_ptr_b79.c had been removed from their row by f692d44ee5
(26 Dec, a Nil Python batch) and ran nowhere for a week. A report full of
false positives is how such a drop gets skimmed past.

## 2027-01-02: blind spots 1, 2 and 3 fixed (Track T's patch)

Track T wrote the patch on seven (outbox/pxx-check-test-wiring.patch) and
pxx applied it. It reads `uses` after `;`, `interface`, `implementation` or
a directive, with Pascal comments stripped and string literals kept;
follows imports to a fixed point, cycles included; and reads
`import x.pas as w` / `import 'x.pas' as w`. It comes with five new guards
in check_test_wiring_devtest.py, one of them negative: an import from an
unwired file counts for nothing. The 15 UNWIRED.txt entries for imported
units are removed. Still open: blind spot 4 (names that runners build),
whose 18 entries stay.
