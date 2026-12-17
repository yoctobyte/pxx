---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a constant expression calling an overloaded function template with explicit arguments (`supports_seek<A>(is_detected<...>{})`) took the newest overload whatever the argument; nlohmann's lexer folded seekable/lazy_token_string to false in its members and unit-user_defined_input had no viable collect_token_chars
---

# A constexpr call took the newest overload whatever its argument

    template <class A> constexpr bool supports_seek(std::true_type)  { return A::supports_seek; }
    template <class A> constexpr bool supports_seek(std::false_type) { return false; }
    static constexpr bool seek = supports_seek<A>(is_detected<detect_seek, A>{});
    ... std::integral_constant<bool, seek> ...     // 0 inside a member, 1 at runtime

CxeCallee (cxx_constexpr.inc) specialized the overloads, newest first, by
their explicit template arguments only, so the false_type one won. Now
CxeArgsFit also checks that each argument whose type is known (substituted
under the bound arguments, specializations resolved) converts to the
parameter, by CxoIcs, before the overload is taken.

Also: a failed call resolution now prints `note: arguments (...)` and up to
eight `note:   candidate ...` lines before the error (CxsNoteCall).

Row: cpp17/a_constexpr_call_takes_the_overload_its_argument_converts_to.
