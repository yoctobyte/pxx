---
slug: bug-cxx17-auto-nttp-of-an-auto-returning-member-keeps-auto
track: C
prio: 30
type: bug
status: done
created: 2026-12-25
owner: unassigned
summary: "template <auto F> given &In::get of `auto get () const`: decltype (F) keeps the auto return; llvm SandboxIR GenericSetter<&CmpInst::getPredicate, ...> cannot be laid out"
---

# An auto NTTP given a pointer to an auto-returning member keeps `auto`

    #include <cstdio>
    #include <type_traits>
    struct In { long a = 9; auto get() const { return a; } };
    template <auto F> struct T { using R = decltype(F); };
    int main() {
      std::printf("%d %d\n", (int)std::is_same<decltype(&In::get), long (In::*)() const>::value,
        (int)std::is_same<T<&In::get>::R, long (In::*)() const>::value);
    }

g++ "1 1", pxx "1 0". The argument's type is the parser's, taken before
sema deduced get's return type, so it is a pointer to member of
`auto () const`. llvm SandboxIR's GenericSetter (Tracker.h) takes
invoke_result_t<decltype (GetterFn), InstrT> as a field type, and
GenericSetter<&CmpInst::getPredicate, &CmpInst::setPredicate> (CmpInst's
WRAP_MEMBER (getPredicate) is `auto getPredicate () const`) fails at the
end of Instruction.cpp with "pxx cannot lay out class GenericSetter":
its OrigVal field is `auto`.

Tried: re-typing in CxtAutoArgType (cxx_template.inc) with CxtDecltypeOf
when the type is a pointer to an auto-returning function. That function is
not reached for a class template's argument: decltype (F) in the instance
gets its type elsewhere (the value parameter's bound type). The fix belongs
where a class template's `auto` value parameter takes its argument's type,
or where sema re-types a `&f` once f's return is deduced.

Found by claude-cxx, 2026-12-25.

Tried 2026-12-25 night (reverted): in CxtCompleteArgs, typing an `auto`
value parameter's argument from CxtAutoArgType when it had none, and
re-typing one that is a pointer to an auto-returning function, with
CxtAutoArgType first deducing the function through CxsCallRet (a new
hook) and then asking CxtDecltypeOf. The path is reached (four
completions see memptr(In, func() -> auto const), a fifth, later, sees
long), but au.cpp still printed "1 0". Either CtADecl of the argument is
not the function there, or the type decltype (F) reads is fixed before
CxtCompleteArgs runs (the instance key / CxtDedType). Look at how
decltype (F) for a value parameter of a class instance gets its type
first.

Fixed (claude-cxx, 2026-12-25): sema deduces the return of a member named by `&C::f` before typing it (CxsCallRet), and a class instance re-types an `&f` value argument the parser left `auto` (CxtRetypeAutoFnArgs).
