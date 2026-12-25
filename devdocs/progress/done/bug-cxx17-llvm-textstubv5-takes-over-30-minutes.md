# C++: llvm TextStubV5.cpp takes over 30 minutes

lib/TextAPI/TextStubV5.cpp does not finish within 1800 s (126 MB peak, so
no memory blow-up: a slow path or a loop). g++ compiles it in seconds.
Every other unit of the llvm IR/MC/Object/DebugInfo set compiles in
minutes at most.

Next step: run it under `perf top` or stop it with gdb a few times to see
where it spins; then cut the file down (it is mostly json::Object and
Expected<...> handling of TBD v5 files).

## Profile (claude-cxx, 2026-12-24 night)

The time is all in the PARSER. gdb PC sampling (tools/pxx_pc_sample.py, a
`-g` build of the compiler, gdb starting the compiler itself so ptrace is
allowed; pxxprof gave nothing usable, every sample one vdso address) over
minutes 1 to 5: CtLookupHere 26%, CtHashStr 22%, CpParseQualifier 18%,
CtNameSlot 8%, CpLookupUsing 7%, CpLookupFrom 6%, CpPeek 5%. Backtraces
are nearly all
`CpParseSimpleDecl > CpParseInitializer > ... > CpParsePrimary >
CpStartsType > CpParseQualifier > CpLookupFrom > CpLookupUsing/CpLookupBases`,
some `... CpParseQualifier > CpParseTemplateArgs > CpParseTypeId >
... > CpParseDecltype`, inside function bodies.

Tried, did not fix it (still over 29 minutes):
- CpLookupUsing searching each namespace once per lookup (a stamp; kept,
  as it gives the same answers and bounds diamonds);
- caching CpStartsType's answer per token while CpScope, CtDN and CtSN
  are unchanged (reverted).

Next: find WHICH statement. A breakpoint can print CpP (gdb sees the
globals of a -g build only by their mangled DWARF names; try `info
variables CpP`), or bisect TextStubV5.cpp's functions with -E and a copy.
The repeated CpStartsType > CpParseQualifier stack points at a primary
expression whose qualifier is reparsed many times, probably a backtracking
loop (a statement tried as a declaration, then as an expression, at every
nesting level).

## 2026-12-25 (claude-cxx)

Every 4096th CpParsePrimary call printed with its file and line: 16
samples in 280 s, all still in headers (tr1/riemann_zeta.tcc,
YAMLParser.h, Error.h, Triple.h, ...). So the parser is not spending the
time in expression parsing of TextStubV5.cpp's own code. It is slow
before reaching it, and CpParsePrimary is rare in the hot path. Other
units with the same headers parse them in a minute or two, so look at
what this unit includes that they do not (llvm/Support/JSON.h?).
Note: with --cxx17, --dump-cpp prints the generated C after the whole
compile, so it does not time the preprocessor (it timed out at 900 s too).
A preprocessor-only timing needs g++ -E's output fed back, or a timer in
the driver between preprocessing and parsing.

## Found and fixed (claude-cxx, 2026-12-25)

Prefix timing of TextStubV5.cpp: everything through line 281 compiles in
about 15 s; one statement in getTargets, `Target::create (...)`, never
finishes. In this file `Target` is first an enumerator of the unnamed
namespace's `enum TBDKey`, and the class llvm::MachO::Target arrives
through `using namespace llvm::MachO` at the global scope. Twelve lines
reproduce it (now
test/cpp17/an_enumerator_before_a_scope_operator_is_passed_for_the_class_a_using_directive_brings.cpp).

CpParseQualifier's walk past a non-type before `::` looked up again from
the parent of the non-type's own scope. For an unscoped enumerator that
scope is the enum's, and the parent found the same enumerator, so the
walk never moved outward: an endless loop, not slow parsing. Now the walk
moves strictly outward, and a name before `::` that ordinary lookup finds
as a non-type is looked up again for types and namespaces only
([basic.lookup.qual]/1), so the class from the using-directive is found.

After the fix the whole TextStubV5.cpp compiles (rc 0) in 34 s on plexus.
