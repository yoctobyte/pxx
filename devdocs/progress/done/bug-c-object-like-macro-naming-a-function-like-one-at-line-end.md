---
slug: bug-c-object-like-macro-naming-a-function-like-one-at-line-end
track: C
prio: 4
type: bug
blocked-by: []
created: 2026-12-09
owner: claude-pxx2
summary: an object-like macro expanding to a function-like macro's name at the end of a line did not take its arguments from the next line; C made a struct of the wrong size, C++ stopped (gcc's target.def DEFHOOK_UNDOC)
status: done
---

# An object-like macro naming a function-like one, at a line's end

gcc's target.def writes

    #define DEFHOOK_UNDOC DEFHOOK
    DEFHOOK_UNDOC
    (generate_internal_label, "", void, (char *buf, ...), ...)

The preprocessor joins the next line when a line ends with a function-like
macro's name (C 6.10.3p10), but DEFHOOK_UNDOC is object-like, so DEFHOOK
stayed unexpanded. The C frontend then parsed something and laid out the
struct at the wrong size, silently; the C++ frontend stopped in every gcc
file that includes target.h.

CPLineEndsWithFnMacro follows object-like replacements to their last name,
16 steps at most, and asks the question of that name.

Test: cpreproc_objlike_fn_join (rc 42, as gcc), a one- and a two-step chain.
Found by tools/cxx/gcc15_census.py.
