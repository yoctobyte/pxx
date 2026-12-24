---
slug: feature-n-dict-views-are-live
title: "dict views follow the dict"
track: N
type: feature
prio: 30
status: backlog
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, dict]
blocked-by: []
summary: "`k = d.keys(); d['b'] = 2; len(k)` answers the count from before the store: keys(), values() and items() are lists of the entries at that moment. Silent."
---

Since 2026-12-24 they print, compare and combine as views (`dict_keys([..])`,
`d.keys() & other`; TPyList.FKind PYSEQ_KEYS/VALUES/ITEMS), but hold a copy.

Two more differences: `d.keys()[0]` answers an element where CPython raises
TypeError, and an OrderedDict's print as `dict_keys` where CPython writes
`odict_keys`.

A live view would keep the dict and refill itself when the dict changed since
(a version count on TPyDict); every reader of a TPyList's FItems and FLen would
have to ask for that first.

Looked into 2026-12-24 (pxx-nilpy), not built. A dict's storage changes in three
places only (TPyDict.store, remove, clear), so a cheaper design than a version
count: the dict keeps a weak list of its open views (a TPyList subclass that
holds the dict) and each of the three updates them, an append or one slot. No
reader of FItems changes. What it needs first is the loop: `ks = d.keys()`,
`for k in ks: d[k + "x"] = 1` ends today because ks is a copy; over a live view it
never ends, where CPython raises "dictionary changed size during iteration".
`for k in d` and `for k in d.keys()` walk a copy too and do not raise.
