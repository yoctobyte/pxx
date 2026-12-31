---
slug: bug-n-nltk-does-not-compile-spawn-trusted-of-an-open-module
title: "nltk does not compile: undefined variable spawn_trusted in inference/prover9.py"
track: N
type: bug
prio: 20
status: backlog
owner: ""
created: 2026-12-31
found-by: pxx nilpy
tags: [nilpy, libraries]
blocked-by: []
summary: "`from nltk.pathsec import TrustError, spawn_trusted` at the top of nltk/inference/prover9.py, reached while nltk.pathsec is still being read, leaves spawn_trusted undefined."
---

`import nltk` (also through lunr) reads about 250 modules in five minutes and
then stops at `undefined variable (spawn_trusted)`, prover9.py:218.
nltk/pathsec.py has the def and imports `nltk.redos`; a small package of the
same shape (a class and a def out of a module that imports this one in a def)
compiles and runs, so it takes another import between them. The
split of such an import in pysub.inc and `PyLateImports` / `PyLateWaits` in pyparser.inc are the
places to look.
