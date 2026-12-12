---
slug: perf-dynsym-lookup-scanned-the-whole-table-per-name
title: "The .dynsym reader scanned a library's whole symbol table for every name"
track: perf
prio: 80
type: perf
status: done
created: 2026-12-12
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "FIXED 2026-12-12. ElfSoFindSymbol (elfdynsym.inc) walked every .dynsym entry of the library for each question, and the C stage asks once per declaration (CRegisterCDataImports and friends), so a C++ TU lowered to C asks thousands of times. On gcc's insn-output.cc it and its ElfU16At/ElfU32At reads were about 15 percent of the samples. Each of ElfLoadMemo's eight cached libraries now gets a hash index of its names on first use, chained in table order so the first matching entry, ElfLast* included, is the one the scan found; it is dropped when the slot is replaced. insn-output.cc: 63.4 s -> 51.7 s, object byte-identical; test/test_elfdynsym.pas passes built by fpc and by pxx."
---
