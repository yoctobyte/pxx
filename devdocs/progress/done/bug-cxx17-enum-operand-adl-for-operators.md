# bug: an operator on enum operands is not looked up in the enum's namespace

Status: done

cmake's census: 14 units "no viable function for a call to `basic_ifstream`"
/ "`open`": `cmsys::ifstream fin(path, std::ios::in | std::ios::binary)`.
From outside std, `std::ios::in | std::ios::binary` took the built-in |, an
int, which no ifstream constructor accepts; std::operator|(_Ios_Openmode,
_Ios_Openmode) was never a candidate.

CxsOperatorCands did argument-dependent lookup for class operands only. An
enumeration operand now adds its innermost enclosing namespace (and an
inline namespace's parent) too ([basic.lookup.argdep]/2), through AddClassNs
on the enum's declaration. CxsEnumOnlyCands still keeps only the functions
that take the enum, so `1 << enumerator` stays built-in.

Test: test/cpp17/enum_operand_finds_operator_by_adl.cpp.
