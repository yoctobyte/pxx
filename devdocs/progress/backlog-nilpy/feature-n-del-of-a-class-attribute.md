---
slug: feature-n-del-of-a-class-attribute
title: "del C.attr and delattr(C, name)"
track: N
type: feature
prio: 15
status: backlog
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy]
blocked-by: []
summary: "`del C.a` on a class is refused at compile time."
---

A class attribute has fixed storage, so a deleted one needs a state of its own:
hasattr and reads through the class and through instances have to see it.
