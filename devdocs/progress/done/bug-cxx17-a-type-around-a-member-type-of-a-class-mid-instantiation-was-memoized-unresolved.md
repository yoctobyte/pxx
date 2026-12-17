---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: CxsResolveT skipped the memo for a member type of a class still being instantiated, but the reference/pointer/function types around it memoized the unresolved answer; json's iter_impl::key() kept `const typename object_t::key_type&` forever (items(), 6 json units)
---

# A type around a member type of a class mid-instantiation was memoized unresolved

nlohmann/json declares `using iterator = iter_impl<basic_json>` and the
reverse/proxy types over it before `object_t`. pxx instantiates
`iteration_proxy_value<iterator>`'s
`decltype (std::declval<IteratorType>().key ())` early, so it resolves
`iter_impl<basic_json<>>::key ()`'s return type
`const typename object_t::key_type &` while basic_json<> has no object_t yet.

CxsResolveT already skipped the memo for that dependent member type (the
internal_iterator fix, ctkDependent arm: `noMemo`). The flag was local,
though. The ctkLRef and ctkFunc calls enclosing it memoized their
unresolved results, and `key ()` kept its stale signature. Binding
`it.key ()` to `const std::string &` then looked for a converting
constructor, deduced `basic_string (const _Tp &, const _Alloc &)` with
the unresolved `_Tp`, and failed in its body:

    basic_string.h:888: no viable function for a call to `_S_to_string_view`

Fix: compiler/cxx_sema.inc. A global, CxsResVolatile, carries "not
memoized" up to every enclosing CxsResolveT call.

Also new: CxsError writes `pascal26: note: in <signature>` before an
error, naming the function whose body was being analysed. Here that was
`basic_string(const typename typename basic_json::object_t::key_type&, ...)`,
which gave the cause straight away.

json census (pxx2's census10, f3872ac46e): the basic_string.h:888 group,
6 units, now compiles (brace-init-copy-semantics, custom-base-class
checked).

Test: test/cpp17/member_return_type_resolved_while_the_outer_class_template_was_incomplete.
The published compiler fails on it.
