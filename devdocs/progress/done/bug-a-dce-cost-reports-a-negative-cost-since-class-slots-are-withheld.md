---
summary: "--dce-cost printed negative costs"
type: bug
prio: 30
track: A
---

# --dce-cost printed negative costs

**Status: fixed 2026-12-25 (dupwt).** The measuring pass kept every class slot live while the real pass keeps only those of classes live code names. Both use the same rule now, and the named slots are withheld there too. Checked by the existing row test_dce_cost_is_a_differential_not_a_subtree_sum (2 / 0 / 1). Reported by the seven session, run 37.
