# bug: a static member candidate's empty object slot ranked as better

`this->EscapeForShell(str, true)` with a non-static
`EscapeForShell(string_view, bool = false, ...) const` and a static
`EscapeForShell(string_view, int)` was ambiguous, 4 cmake units
(cmGhsMultiTargetGenerator, cmLinkLineComputer, cmLocalGenerator,
cmRulePlaceholderExpander).

Cause: CxoBetterRow compared slot 0 (the implied object parameter) even
when one candidate is static and has no conversion there; the empty
`cxcNone` compared as better. [over.match.best]/1: the static member's
implied object parameter is neither better nor worse, so slot 0 is skipped
when either side has none.

Test: cpp17/static_member_object_parameter_neither_better_nor_worse.
