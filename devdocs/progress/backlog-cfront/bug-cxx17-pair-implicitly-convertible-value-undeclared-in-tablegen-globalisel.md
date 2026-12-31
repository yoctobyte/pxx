# C++: std::pair's _PCC::_ImplicitlyConvertiblePair finds no `value` (4 TableGen GlobalISel units)

Found by the llvm/clang re-census on 1 Jan 2027 (bin18, master 2d4fc7d5ae has it too).
Units: llvm/utils/TableGen/GlobalISelEmitter.cpp, GlobalISelCombinerEmitter.cpp,
Common/GlobalISel/GlobalISelMatchTable.cpp, GlobalISelMatchTableExecutorEmitter.cpp.

    note: in static bool std::_PCC<, _T1, _T2>::_ImplicitlyConvertiblePair()
          [with bool = 1; _T1 = const llvm::Record*; _T2 = llvm::SMRange; ...]
    error: /usr/include/c++/15/bits/stl_pair.h:190: C++: `value` was not declared

`__and_<is_convertible<const _U1&, _T1>, is_convertible<const _U2&, _T2>>::value`
does not resolve. The pair is Record's DirectSuperClasses element
(`std::pair<const Record *, SMRange>`, Record.h:1663).

## Repro (g++ accepts it), with the unit's flags

    #include "Common/CodeGenDAGPatterns.h"
    namespace llvm {
    class RuleMatcher {
      SmallMapVector<const Record *, int *, 1> PhysRegOperands;
    };
    class PredicateMatcher {
    public:
      PredicateMatcher() {}
      virtual void emit(RuleMatcher &Rule) const = 0;
    };
    }

Copy and test script: /data/tmp/pxx-sdred/pairrepro/ (s17.cpp, t.sh with
SRCF=..., gflags.txt). Each of these makes it go away: no constructor; the
virtual taking `int` in place of `RuleMatcher &`; no SmallMapVector member;
Record.h in place of CodeGenDAGPatterns.h. Constructing, copying or
push_back'ing a `std::pair<const Record *, SMRange>` directly compiles fine.

So the pair copy is reached from emitting PredicateMatcher (constructor +
vtable) through RuleMatcher's members, inside some instantiation where
`__and_<...>` is incomplete: probably an instantiation cycle (compare
bug-cxx17-clang-modulemap-variant-storage-bool-never-folds: the value argument of an instance in
progress). PXXDBG=cxe.fail,cxe.why shows many `value` names not folded; the
first one is at token 52182.
