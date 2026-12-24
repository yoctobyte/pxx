# bug: a member constructor template of a class template over a template instance is not viable

    template <typename T> struct AR {
      const T *Data = nullptr; size_t Length = 0;
      AR(const T &One) : Data(&One), Length(1) {}
      template <size_t N> constexpr AR(const T (&Arr)[N]) : Data(Arr), Length(N) {}
    };
    template <typename T> struct EA { const char *Name; T Value; };
    struct G { const char *Name; int Value; };
    static const G PG[] = { {"A", 1}, {"B", 2} };
    static const EA<int> PA[] = { {"A", 1}, {"B", 2} };
    AR<G>(PG).Length        // g++ 2, pxx 2
    AR<EA<int>>(PA).Length  // g++ 2, pxx: no viable function for a call to `AR`

Found 2026-12-24 by llvm: lib/BinaryFormat/DXContainer.cpp:69 and
include/llvm/Option/ArgList.h:211 (`ArrayRef(RootFlagNames)`, an array of
`EnumEntry<RootFlags>`; `arg_iterator`). These stop BinaryFormatTests and
OptionTests from linking. CTAD is not the cause: the explicit
`AR<EA<int>>(PA)` fails the same way.

What is known:
- It needs the class template's own T to be a class template instance:
  EA<int> (an aggregate) and EE<int> (with a constructor) fail; a plain
  class G, with or without a constructor, works.
- A free function template `template <class T, unsigned long N> n(const T
  (&)[N])` deduces N from the same arrays fine.
- The candidate note prints the template as `void AR::AR(const T (&)[])`,
  T not substituted. In CxtDeduceType, P's element `const T` is the outer
  T (CxtSlot < 0, "already bound"), so deduction itself passes. The
  failure is after it: substitution or the conversion check. A guess, not
  checked: the outer T is bound to an unresolved `EA<int>` (ctkSpecial)
  that does not compare equal to the argument's resolved class.

Repro (whole file): scratchpad copy at
/tmp/claude-1000/s/156743642198/scratchpad/trie/ar7.cpp; the snippet
above with main and <cstdio> is all of it.
