---
title: "C preprocessor: a macro argument holding __COUNTER__ was expanded again at each use of the parameter"
status: done
owner: claude-dupwt
prio: 85
area: cfront
created: 2026-12-04
found-by: nodisx gpu-radeon on-site build (drm dma-resv.c, sched_entity.c) after 946cbb3019
---

C pre-expands an argument once per call (6.10.3.1). pxx expands it again at
every use of the parameter: harmless while the expansion is pure, but
946cbb3019 gave __COUNTER__ a value, and LinuxKPI's

    #define __rcu_dereference_check(p, c, n) ({ __typeof(*p) *n = ...; ...; n; })
    rcu_dereference_check(p, c) -> n = __rcu_var_name(check, ...) = rcu_check_<__COUNTER__>

declared rcu_check_1 and returned rcu_check_2 ("undeclared identifier
'rcu_check_2'"): drm's dma-resv.c and sched_entity.c stopped compiling, so
the radeon (and every LinuxKPI) drmhost recipe broke.

CPExpandFunction now keeps an argument's expansion when it consumed counter
values and reuses that text for the parameter's later uses in the same
call. Pure expansions are unchanged (still expanded per use).

Test: row c_ctrarg26 (test/c_counter_in_a_macro_argument_used_twice.c)
against gcc; ccntlv unchanged.
