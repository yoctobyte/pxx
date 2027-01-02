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
