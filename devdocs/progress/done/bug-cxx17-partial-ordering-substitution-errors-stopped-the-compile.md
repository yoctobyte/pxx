---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: partial ordering substituted unique types into a parameter like unordered_map<K, V, H, E, A>&; an error while instantiating that class stopped the compile; it now runs as a probe (json unit-enum_keyed_maps)
---

# Partial-ordering substitution errors stopped the compile

CxtAtLeastAsSpecialized substitutes unique synthesized types for t1's
parameters into its parameter types. For nlohmann/json's
`from_json (const BJ &, std::unordered_map<K, V, H, E, A> &)` that
instantiated `unordered_map<__synth...>`. Its `_Hashtable` default
(`__cache_default`) asks `is_nothrow_invocable<const __synthH &, const
__synthK &>`, and analysing `__call_is_nt`'s body raised "the called
object has no operator()" as a hard error.

Fix: compiler/cxx_template.inc. The substitution runs with CxtProbe
raised. An error inside it is a failed substitution, and the parameter
becomes a unique type, the same as an existing CxtSubstFailed.

Test: test/cpp17/partial_ordering_over_an_unordered_map_parameter_is_no_hard_error.
The published compiler stops on it. json unit-enum_keyed_maps and
unit-enum_keyed_maps_default now compile, and a reduced program runs
the same as g++.
