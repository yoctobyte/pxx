---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a function template declared, named by a using-declaration, then defined by a later declaration: instances made through the using had no definition and were left undefined externals (llvm HashingTest link error)
---

# A function template named by a using before its definition

llvm Hashing.h declares `template <typename T, typename U> hash_code
hash_value (const std::pair<T, U> &arg);`. get_hashable_data says `using
llvm::hash_value;`, and the template is defined at the end of the header.
A pair with padding (`std::pair<unsigned long long, char>`) is hashed
through that using. The instance's pattern was the bodiless declaration.
CxiDefinition follows CtDPrev, which function redeclarations never set, so
it did not find the definition. The instance was emitted as an extern, and
ADTTests failed to link on `hash_value<unsigned long long, char>`.
A direct call worked: its overload set holds both declarations.

Fix: compiler/cxx_template.inc CxtInstantiateFunc0. A pattern without a
body takes the body of a template in the same scope that is the same
template (CxoSameTemplate) and has one, under that template's parameters.

With this and the base-class enumerator fix, ADTTests (all of lib/Support
and the 90 ADT test objects rebuilt by pxx at this tree) passes 1747/1747.

Test: test/cpp17/function_template_named_by_a_using_before_its_definition_is_instantiated.
The published compiler fails on it.
