---
slug: feature-cpp17-mangling-of-dependent-signatures
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: the mangler had no expressions, so a function template whose signature uses decltype(...), typename Q::name or an expression template argument (enable_if<is_int<T>::value>, Arr<N + 1>) could not be named. cxx_abi.inc gains the ABI's <expression> (literals, fp_, T_, operators, calls, unresolved and scoped names, member access, sizeof, casts), decltype types (Dt/DT) and N<Q><name>E for a non-class qualifier. cxx_abi_bridge.inc translates the AST (CxbExpr), numbering function parameters from the pattern. Row cxx_dependent_mangle: 14 symbols equal to g++'s, substitutions included."
status: done
---

# Mangling of dependent signatures

libstdc++ declares many function templates whose signature is dependent: `enable_if` return types, `decltype(std::declval<T>() ...)` trailing returns, `typename iterator_traits<I>::difference_type`. A specialization's symbol mangles the pattern's signature, so these need the ABI's expression grammar (5.1.6).

## cxx_abi.inc

- Expressions `CxaE*`: `cxxeLit` (L<type><value>E), `cxxeFParam` (fp_, fp0_ ...), `cxxeTParam` (T_ ...), `cxxeUnary` / `cxxeBinary` (operator codes, `CxaOpCode` maps the tokens), `cxxeCall` (cl ... E), `cxxeName` (an unresolved name with optional template args), `cxxeScoped` (sr <type> <name>), `cxxeMember` (dt / pt), `cxxeSizeofT` (st), `cxxeSizeofE` (sz), `cxxeCast` (cv / sc / cc / rc / dc).
- Types: `cxtDecltype` writes Dt e E for an id-expression or member access and DT e E otherwise; `cxtDepMember` writes N <Q> <name> [<args>] E for `typename T::name`. Both are substitution candidates like other types.
- Template argument `cxaExpr`: X e E; a literal is L...E and a lone template parameter T_.

The constant prefixes are `cxxe` and `cxtDepMember` because FPC identifiers ignore case: `cxeName` would be `CxeName` in cxx_constexpr.inc, and `cxtDependent` would be `CxtDependent` in cxx_template.inc.

## cxx_abi_bridge.inc

`CxbExpr` translates an AST expression. A name that resolves to a function parameter (through `CtNDecl`, or looked up in the pattern's parameter scope `CxbExprScope`, set by `CxbSymbol`) becomes fp<n>_. A non-type template parameter becomes T<n>_, `Q::name` with Q dependent becomes sr, and anything else an unresolved name. `ctkDecltype` and `ctkDependent` types are mangled. `typename C<T>::name` with a class-name qualifier is a nested name under C<T>, so it shares C<T>'s prefix candidates. A value template argument that is still an expression is mangled as X...E.

## Test

Row `cxx_dependent_mangle` builds 14 function templates as the parser leaves them: names in decltype unresolved, value arguments as expression nodes. Each specialization's symbol is one g++ emits for `cxx_dependent_mangle_oracle.cpp`:
`_Z2f1IiEDTplfp_Li1EET_`, `_Z2f5IiEN9enable_ifIXsr6is_intIT_E5valueEiE4typeES2_`, `_Z3f10ILi2EEv3ArrIXplT_Li1EEE`, `_Z3f13IiEDTcvT_fp_ES0_` and ten more. Built with fpc and pxx; the other template and ABI rows are unchanged.

Not yet: a resolved function name in an expression (`std::declval<T>()` mangles as `L_Z...E`), `fL` for parameters of an enclosing function, pack expansions (sp), new/delete/throw, braced initializers.
