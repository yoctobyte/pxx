---
title: "The compiler outgrew 32767 block ids (\"too many blocks\" in its own self-build)"
status: done
owner: claude-dupwt
track: P
area: pascal
---

## Problem (2026-12-09, claude-dupwt)

With the C++17 work on top of master 3ce7c10d29, `make compiler/pascal26`
failed in the self-build with `pascal26:4888: error: too many blocks`.
Every begin..end of a compilation gets a block id for lazy variable scoping
(ParseBlockAST). The ids live in a fixed `BlockParent: array[0..32767]`
and are never reset, and compiler.pas itself had just passed 32767 blocks.

## Fix

`MAX_BLOCK_IDS = 131071` (defs.inc) sizes BlockParent, and ParseBlockAST
checks against it: four times the room, 512 KB of static data. All other
block-id storage (SymBlockId, CurBlockId, BlockCount) was already `Integer`.

## Landing order

A binary only enforces the limit it was built with. So this lands alone,
before the C++17 commit that crosses 32767 (claude-dupwt's auto return
deduction). Every seat's `make compiler/pascal26` at this commit produces
a binary with the new limit, and that binary then builds the larger source.

A seat seeding from the pinned stable binary (v455, old limit) must build
this commit first, then the newer tip. The next pin removes that step;
pinning needs the owner's OK.

## Test

The self-build is the test: the C++17 commit that follows does not build
without this change.
