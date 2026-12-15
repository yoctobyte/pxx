---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a temporary made in one arm of ?: (lvalue result) was destroyed even when the other arm ran; prvalue ?: and && / || arms leaked theirs
---

cmake cmCTestBuildCommand::InitializeHandler:
`const std::string& tg = !Target.empty() ? Target : M->GetSafe("CTEST_BUILD_TARGET");`
built the std::string argument only in the false arm but destroyed it
after the full-expression regardless: "free(): invalid pointer"
(RunCMake.ctest_build, pxx2's condref repro).

A full-expression temporary now carries an optional flag (CxgFTG). Each
arm of ?: (CxgAddr's lvalue form and CxgExpr's prvalue form) and the
right operand of && / || flag the temporaries they make (CxgGuardArm,
`tgN = 1` as the arm runs); the destructor runs only if the flag is set
and clears it for a loop's next round (CxgFTDtor). The prvalue ?: and
&& / || forms used to drop such temporaries from the list, a leak.

Test: cpp17/temporary_made_in_one_arm_of_a_conditional_is_destroyed_only_if_that_arm_ran.
