---
title: "C++17: a constructor or destructor defaulted at its out-of-class definition was emitted nowhere"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. leveldb's env.cc 'Env::Env() = default;' and 'SequentialFile::~SequentialFile() = default;' (also the RandomAccessFile, WritableFile and Logger destructors): pxx's env.o defined none of them, nor the vtables and typeinfo keyed on those destructors. A leveldb_tests link with pxx objects had dozens of undefined references. The parser set cdfDefaulted as for a member defaulted in its class (inline, emitted on use, never a key function). Out of class, it is user-provided ([dcl.fct.def.default]/5). For a destructor or default constructor that is an empty body, now given at the '= default' and marked out of line (CpSetAlt), so it is exported and is the key function. Known gaps: a defaulted copy or move written out of class still takes the defaulted path; the deleting destructor stays local (only the class's own vtable, emitted in the same object, refers to it). Test test/cpp17/defaulted_out_of_class_is_this_units_definition.cpp (checked with nm)."
---
