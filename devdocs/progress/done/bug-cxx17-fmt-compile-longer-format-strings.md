---
title: "C++17: fmt FMT_COMPILE with specs or several fields does not compile (two separate errors)"
status: done
area: cxx17-frontend
created: 2026-12-22
---

`FMT_COMPILE ("{}")` works since the class-valued constant evaluation.
Each of these stops with its own error (fmt/compile.h, header-only):

- `fmt::format (FMT_COMPILE ("{:>5}"), "xy")`: "`compile_format_string` is
  used before its return type is deduced".
- `fmt::format (FMT_COMPILE ("{0}{1}{0}"), 1, 2)`: compile.h:518, "no
  viable function for a call to `format`".

`PXXDBG=cxe.why` shows no `if constexpr` left unfolded in any of them.

Fixed 2026-12-22: text around a field, `FMT_COMPILE ("a{}b")`. A template
argument naming a constexpr local of the template body kept the pattern's
local and was silently 0 (row cpp17/a_template_argument_names_a_constexpr_
local_of_its_template).

Fixed 2026-12-23: `{0}`, `{:d}` and `{:>5}` (the constant evaluator handles fmt's
parsers: bug-cxx17-constant-evaluation-lost-writes-through-references). Left:

- `{0}{1}{0}`: compiles through sema, then the C++ front end's output has
  "undeclared identifier 'get' used as value".

The last one, `{0}{1}{0}`, fixed 2026-12-23: a branch if constexpr discards
still names get_type<-1, Args>; analysing get<-1>'s body for its return type
marked get<-2> used. Such uses are held until the function is used itself
(CxsHold in cxx_sema.inc). All five forms equal g++. Row
cpp17/uses_in_a_body_analysed_for_decltype_do_not_count.
