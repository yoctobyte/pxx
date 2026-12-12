---
title: "C++17: cmake's cmjsoncpp json_value.cpp never finishes (>15 min, 8 GB): class substitution redoes work"
status: done
owner: claude-pxx
area: cxx17-templates
created: 2026-12-12
summary: "FIXED 2026-12-12: an alias-template specialization (jsoncpp's Allocator<char>) keyed the instance cache by its spelling, so every use made a fresh basic_string instance; CxtTypeKeyS now keys it by the type it substitutes to. json_value.cpp compiles its templates in 8 s; it then stops on _S_select_on_copy (bug-cxx17-jsoncpp-map-copy-select-on-copy-no-viable-function)."
---

Reported by pxx2 from the cmake census, on 908c403d3c and on 24f03dd556
(pragmas stripped). Source:
/data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_value.cpp,
flags /data/tmp/testtmp/my3/cm/jv.flags plus the system flags, `--cxx17 -c
-fno-exceptions -fno-rtti`. Run under a memory cap.

Fewer than 5,000 class instances in 4 min: not an instance explosion.
Stack samples at 60 s and 150 s cycle:

    CxtInstantiateClass <- CxeArgEntity <- CxtSubstType0 <- CxtCloneMembers
      <- CxtPushEnclosing <- CxtInstantiateClass <- CxtDependent <- CtTySpecial
    (also CxtBound <- CxtNestedInstance)

Hashing CxtSpecialize's linear lookup did not help (pxx2's patch at
/data/tmp/testtmp/my3/cm/spec-hash.patch).

## Fixed 2026-12-12

- CxtTypeKeyS: a non-dependent alias specialization is keyed by the type
  it substitutes to (CxtSubstFailed cleared around that substitution; a
  stale outer flag kept the alias spelling). Was the runaway: >15 min to
  8 s.
- CpSameRedeclType resolves alias specializations (CpAliasTypeHook =
  CxtAliasType), and CpSpecialIsInstance takes an explicit specialization
  (char_traits<char>) as its own instance: the out-of-line
  `Value::operator[](const String&) const` was a second, ambiguous
  declaration.
- CxtExplicitSpecOfType: matched by the completed argument key too, so
  `template <> inline String Value::as<String>() const` is found and
  emitted.

Tests: cpp17/alias_allocator_string_through_containers,
cpp17/explicit_member_spec_inline_of_alias_string.
Still open: json_value.cpp's next error, see
bug-cxx17-jsoncpp-map-copy-select-on-copy-no-viable-function.
