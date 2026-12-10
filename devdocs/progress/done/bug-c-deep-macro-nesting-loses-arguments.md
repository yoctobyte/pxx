---
title: "C preprocessor: macros nested past 32 levels lost arguments; arg slots overflowed past 17"
status: done
owner: claude-dupwt
area: c-preprocessor
---

# C preprocessor: deep macro nesting

gcc's generated insn-extract.cc failed with "expected an expression (at `]`)".
`&XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XEXP (XVECEXP (pat, 0, 0), 1), 0), 0), 0), 0), 1), 0)`
expanded its outermost argument to nothing: `...->u.fld[]).rt_rtx`. Each
XEXP is two expansion levels (XEXP, RTL_CHECK2). A plain XEXP chain broke
at ten deep.

Causes, all in cpreproc.inc and defs.inc:

1. The per-level scratch strings were 33 separate globals (CPTempStr0..32,
   CPExpandedArg0..32), selected by `case level of` with no `else`. Past
   level 32, setting, expanding into and appending an argument did nothing,
   so the argument came out empty. Only CPExpandRange checked its level.
2. CPArgStart/CPArgEnd reserve CPREP_ARGS_PER_LEVEL (512) slots per level,
   and argBase reaches `(level + 1) * 512`. MAX_CPREP_ARGS was 9216, 18
   levels' worth, so levels past 17 wrote out of bounds, silently.
3. CPActiveMacros (64 entries) was pushed with no bound check.

Fix:

- CPTempStrs / CPExpandedArgs are static arrays over
  0..CP_MAX_EXPAND_LEVEL (160). They are static so a reference passed down
  a recursion stays valid.
- Every per-level helper checks its level (CPCheckLevel).
- MAX_CPREP_ARGS = (CP_MAX_EXPAND_LEVEL + 2) * 512.
- CPActiveMacros is sized to the level limit plus 64, and every push is
  checked.
- Overflowing any of these is now the error "C macro nesting too deep",
  never a silent truncation.

This preprocessor is shared with C compiles.

Test: `test/cpp17/deep_macro_nesting.cpp` (seven XEXP around an XVECEXP,
and twelve deep), `--cxx17` row. The old compiler fails it.
