---
summary: "RPosEx('an', s, n) with n beyond the end gave 0 (since a00a5a1872); fpc does that for a Char only"
type: bug
prio: 30
track: P
status: done
---
# RPosEx of a string past the end finds nothing

fpc has two: RPosEx(Char) gives 0 when the offset lies past the end, RPosEx(string) starts at the
end. a00a5a1872 took the first rule for both. Now there are two here as well.

Test: `test_strutils_edge_cases`, which was red since that commit.
