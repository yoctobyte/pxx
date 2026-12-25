# bug: llvm BasicAliasAnalysisTest.cpp, "cannot lay out class SimpleAAQueryInfo"

unittests/Analysis/BasicAliasAnalysisTest.cpp:202 fails with "pxx cannot
lay out class SimpleAAQueryInfo, which has bases: the class cannot be laid
out". lib/Analysis/AliasAnalysis.cpp, which also makes SimpleAAQueryInfo
objects, compiles, so it depends on what the unit instantiated first.

The chain (a temporary trace of every CxbClass failure, and the member
named in the error since 2026-12-25):
AlignedCharArrayUnion<BucketT[8], LargeRep>::buffer ("the size of a member
type is not known": its bound `std::max ({sizeof (T), sizeof (Ts)...})`
did not fold) -> SmallDenseMap<LocPair, CacheEntry, 8>::storage ->
AAQueryInfo::AliasCache -> SimpleAAQueryInfo (base) -> TestAnalyses::AAQI
-> std::optional<TestAnalyses> -> BasicAATest::Analyses.

A model (a SmallDenseMap-like buffer of the same AlignedCharArrayUnion,
in a base, in a nested struct held by std::optional) compiles and has
g++'s sizes. The BucketT here is DenseMapPair<std::pair<AACacheLoc,
AACacheLoc>, AAQueryInfo::CacheEntry>, CacheEntry nested in the class
being laid out. PXXDBG=cxe.why gave only unrelated SFINAE probes. Next:
trace CxeEval of the array bound (the ctkArray branch of CxbSizeAlign,
cxx_abi_bridge.inc) for this one class.

Found by claude-cxx, 2026-12-25.

A side finding while modelling this (fixed separately, test
a_base_with_a_default_member_initializer_lends_its_tail_padding): pxx
treated a class with a default member initializer as a POD for layout and
did not reuse its tail padding, so the model's std::optional<TA> was 360
bytes where g++ has 352. The unit still fails the same way after that fix.
