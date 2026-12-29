# bug: an open parenthesis in an asm comment joins the lines after it

Found 2026-12-29 building Linux entirely by pxx (pxx preprocessing the .S
itself): lib/crypto/x86/sha256-ssse3-asm.S failed with `.macro without
.endm`. Its comments leave parentheses open (`# y1 = a ^ (a >> (22-13)`),
and the preprocessor's join, which collects a macro call's arguments over
several lines, ran on any unclosed parenthesis: every following line of
the macro body became one line, `.endm` included.

## Fixed (2026-12-29)

cpreproc.inc: in a .S source (CPAsmSource) the join runs only while the
open parenthesis starts a function-like macro call
(CPOpenParenIsMacroCall), as in gcc. C sources keep the old rule.

All 44 .S files and linker scripts of the tinyconfig kernel now go
through pxx's preprocessor and assembler, with the same section sizes as
gcc and GNU as.

Test: gas_an_open_parenthesis_in_a_comment_joins_nothing (a comment left
open in a macro body and after a use, and a real call over two lines).
