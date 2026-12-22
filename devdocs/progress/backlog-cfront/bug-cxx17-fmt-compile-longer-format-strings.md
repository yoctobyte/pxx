---
title: "C++17: fmt FMT_COMPILE with text, specs or several fields does not compile (three separate errors)"
status: open
area: cxx17-frontend
created: 2026-12-22
---

`FMT_COMPILE ("{}")` works since the class-valued constant evaluation.
Each of these stops with its own error (fmt/compile.h, header-only):

- `fmt::format (FMT_COMPILE ("a{}b"), 42)`: compile.h:449, "no viable
  function for a call to `parse_tail`". The template argument is `end`, a
  local `constexpr auto end = parse_text (str, POS + 1)`.
- `fmt::format (FMT_COMPILE ("{:>5}"), "xy")`: "`compile_format_string` is
  used before its return type is deduced".
- `fmt::format (FMT_COMPILE ("{0}{1}{0}"), 1, 2)`: compile.h:518, "no
  viable function for a call to `format`".

`PXXDBG=cxe.why` shows no `if constexpr` left unfolded in any of them.
