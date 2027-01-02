# C++ (llvm OpenMPDecompositionTest): sema grows past 8 GB

Found by llvm census 4 (2026-12-27), unittests/Frontend/OpenMPDecompositionTest.cpp,
once std::visit over large variants worked (281ff63a2d).

tomp::ClauseT is a std::variant of ~100 clause alternatives, visited by
several generic lambdas (StringifyClause::to_str and others). pxx's RSS
grows steadily, ~40 MB/s: 1 GB at 80 s, 3 GB at 110 s (debug build), and
past the 8 GB cap at ~220 s. Without the cap it reached ~83 GB, and
systemd-oomd killed a whole tmux window. Run it ONLY under
`systemd-run --user --scope -q -p MemoryMax=8G -p MemorySwapMax=0 timeout -k 5 N`.

Stack at 3 GB: CxsDrain (from CxgEmit) -> CxsFunction -> CxsCall
`__invoke_impl` -> CxoResolve0 -> CxtSpecialize -> CxtSubstType, the
CtList arena at ~46M entries. So the cost is instantiation volume: every
visitor x alternative instantiates the __invoke / __visit_invoke chain.
Each instantiation keeps everything it allocated (lists, nodes, types;
nothing is freed).

The mangler was a second cost (every substitution key a full raw re-mangle,
linear substitution lookup). 9fb6fb63a1 + a4e088f8a3 hash it and cache per
symbol, not landed yet as of this ticket.

Next: count instantiations per template (PXXDBG) to see whether something
is instantiated again and again (a memo miss) rather than once per
(visitor, alternative).

## 2027-01-02: two causes found; the first has a fix in a patch, not landed

Still past 8 GB at ~3 min with master 8810a56167 (+ 61c1e5aeae).

1. Partial ordering, both kinds, re-ran for every call or instance it
   decided. Each run synthesized new `__synth` types and specialized
   templates with them, and all those instances are kept:
   __extra_visit_slot_needed<__synth...> was 4446 of the first 20000
   specializations, and 171542 synthesized types existed by then. A cache
   of the answers fixes that: CxtMoreSpecialized keyed by t1, t2, nArgs
   and the enclosing bindings (CxtEnclosingKey, factored out of
   CxtSpecialize), and CxtSpecAtLeast keyed by s1, s2 and CxtOrderTmpl. At
   the same point: 318 synthesized types, 161k declarations instead of
   484k, heap 805 MB at the last new specialization. Patch:
   /scratch/pxx-sdred-cxx/omp/ordcache.patch, also on branch
   claude/ordcache. Not landed: it alone does not make the unit compile,
   and it needs its own row and canaries run.
2. With that in, the memory goes in the mangler, not in instantiation.
   gdb at 3 GB RSS: CxgFunction → CxgNeedStruct → CxgTag → CxaMType
   recursing through CxaMTArgs / CxaMPrefixEx / CxaRawType, 50 frames deep.
   The first struct tag of such a type never finishes: no tag was reported
   at all (probe on every 2000th tag and on any over 20000 chars). Likely
   the substitution-free raw strings (CxaRawMode keys): inside raw mode
   CxaMType recurses without CxaRawType's memo, and a type whose arguments
   repeat the 100-alternative variant expands it in full at every
   occurrence. Next: memoize inside raw mode, or key substitutions by
   type identity (CxtTypeKeyS-like, 'C<decl>') rather than by raw mangling.
   A C struct tag has no linkage, so a long one could also become
   `cxd<decl>`.

Later the same day, both not enough, not landed
(/scratch/pxx-sdred-cxx/omp/rawmemo-taghash.patch):
- CxaMType in raw mode memoized like CxaRawType: the gdb stack at 3 GB moves
  out of the mangler.
- Struct tags over 256 characters hashed (C tags have no linkage).
With these and the ordering cache, it still passes 8 GB at ~2 min. At 3 GB
the memory is the C text of one function being built
(CxgFunction, cxx_emit.inc:6833, AppendString). The next step is to measure
that text: which names make it long (the function symbols must stay the
full mangled names), and whether the body is repeated.

## Fixed 2027-01-02: heap fragmentation, then the token pool

The unit now compiles: rc 0, 1232 s, 6.4 GB peak, a 205 MB object.

1. The out-of-memory was fragmentation, not live data. FPC heap at the
   2800th emitted function: 1031 MB used, 5986 MB size, 4954 MB free.
   A memory-manager hook logging every block of 1 MB or more put 33 GB
   of reallocations in CxgFunction's AppendString to CxgFuncs (and
   CxgProtos, CxgTypes through CxgNeedProto): each append moved a string
   of tens of MB to a block a little larger than the one it freed, and
   the freed blocks were never reused. Fix: CxgSpillAll (cxx_emit.inc), at
   every function, moves each of CxgFwd, CxgTypes, CxgProtos, CxgFuncs
   past 1 MB into a list of pieces; CxgUnspill joins each with one
   allocation at the end. CxgGlobals is kept whole, as code keeps offsets
   into it. The side tables indexed by decl, type, node or scope id
   (CxbDeclMemo, CxsUsed, CxgTagMemo, ...) also grow by half now instead
   of a fixed 64..4096: same pattern, smaller.
2. The C it writes is 574 MB: 1.56 M identifiers, 568 MB of identifier
   text, 112581 distinct, 98 MB of which are distinct names of 24 chars or
   more (up to 4268). The C lexer copied every occurrence into the 64 MB
   token pool ("token char pool overflow"). Now an identifier of 24 chars
   or more is stored once (CLexIdFind, clexer.inc; a hit is compared
   character by character), and TOKCHAR_CAP is 256 MB.

Tried before and not needed (patches kept): the partial-ordering cache
(claude/ordcache; cuts synthesized types 171542 -> 318, worth landing on
its own later), the raw-mode mangler memo and hashed long struct tags
(rawmemo-taghash.patch).

Test: cpp17/more_than_a_megabyte_of_c_functions_naming_long_types (3.7 MB
of C, equal to g++).

Still slow: 20 min for one unit, most of it writing and re-lexing 574 MB
of C. Shorter C names for types with internal linkage would be the next
step (perf, not a fault).

Not yet linked or run: one static constructor comes out as an undefined
global (bug-c-a-static-function-declared-then-called-then-defined-stays-an-undefined-global; frank: the object writer cut section numbers to 16 bits, 99274 sections).
The test binary needs about 30 llvm libraries that the shared g++ build does not have.

Later the same day: TOKCHAR_CAP 256 MB as a static array would have been BSS
past NetBSD's 256 MB default data limit. TokChars is a dynamic array now,
16 MB at start, grown by half by TokCharFits up to a 1 GB ceiling; the 59
overflow checks call it.
