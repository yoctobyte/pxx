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
