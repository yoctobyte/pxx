---
slug: bug-n-cached-property-and-deleter-are-refused
title: "functools.cached_property and @x.deleter are refused"
track: N
type: bug
prio: 50
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes]
blocked-by: []
summary: "Both were reported as errors."
---

## Fixed

PENDING-COMMIT: PySubAccessors makes a cached_property a property that runs the def once, and a deleter a method that `del o.x` calls. Test: `test_nilpy_cached_property_and_deleter`.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
