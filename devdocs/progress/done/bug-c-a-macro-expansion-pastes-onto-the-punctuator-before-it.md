---
slug: bug-c-a-macro-expansion-pastes-onto-the-punctuator-before-it
track: C
prio: 60
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (shared/ask-password-api.c)
tags: [cpreproc, macros]
summary: "The text-based preprocessor spliced an expansion straight against the punctuator beside it: `#define K -1` then `-K` read back as `--1` (pre-decrement: 'expected ]' in a designator, '++/-- operand is not an lvalue' in an expression); `#define EQ =` then `z EQ= 5` became `==` where gcc refuses."
---

# A macro expansion pastes onto the punctuator before it

pxx's preprocessor produces TEXT that the C lexer reads again, so the token
boundary between an expansion and its neighbour was lost whenever both
sides were punctuator characters.

## Fix (cpreproc.inc, clexer.inc)

- CPAvoidPasteAt: after an object macro, a function macro or a
  substituted argument is appended, if the characters either side of the
  junction are both paste-prone punctuators (`+-&|<>=!*/%^#:.`), a #2
  marker goes between them. CPAvoidPasteNext does the same for the
  expansion's end against the following source character.
- #2, not a space: gcc's separator is invisible to `#x` (XSTR(-K1) is
  "--1"), so stringification, `#__VA_ARGS__` and the raw `##` operands strip
  #2 as they strip the #1 paint marker. The C lexer and the #if
  evaluator's space skip treat #1 and #2 as white space.

Row c_mpaste26 (gcc-identical): -K, +P, z-K, NEG(-3), NEG(K), `AMP&`,
ID(-)ID(-)z, the systemd designators, XSTR of each, and #if over them.
