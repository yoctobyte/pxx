---
summary: "C++: after `using namespace std`, enable_if_t<is_integral_v<T>, int> = 0 held for every type"
type: bug
prio: 80
track: C
---

# C++: after `using namespace std`, enable_if_t<is_integral_v<T>, int> = 0 held for every type

**Status: done 2026-12-29 (dupwt).** A dependent value argument naming something a using-directive brings in stayed unresolved: it folded to 0, or the constraint held for every T and the wrong overload was called without a word. CxeTemplateName falls back on the parser lookup, which follows directives.
