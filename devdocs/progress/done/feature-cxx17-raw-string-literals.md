# feature: C++11 raw string literals

Status: done

cmake's census: 28 units stopped at "expected `)`" / "expected `;`" on a
raw string (regexes like R"(^([0-9]+(\.[0-9]+)?)$)", XML and CMake snippets).

CPReadLine (cpreproc.inc), in --cxx17 only: a `"` right after R, LR, uR, UR
or u8R as a whole token reads up to `)delim"` and puts an ordinary literal in
the line, the prefix kept and R dropped, `"` and `\` escaped, a newline as \n
(counted as a swallowed physical line, so the line numbers after it stay
right). The rest of the preprocessor (comments, splices, macro names) and the
lexer then see a plain string. A CR inside is dropped.

Test: test/cpp17/raw_string_literals.cpp.
