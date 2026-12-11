---
title: "C++17: dynamic initialization of a file runs in definition order"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

cx_global_init ran the globals' initializers in the order the emitter's work
list reached them. A constant defined in a header is reached only when
something uses it, so gcc's i386-common.cc built processor_alias_table from
PTA_64BIT & co (constexpr wide_int_bitmask objects, dynamically initialized)
before they were computed: every CPU had no ISA flags and pxx-built cc1
stopped with "CPU you selected does not support x86-64".

CxgAddInit keys each initializer by its token position, and CxgEmit sorts
them before writing cx_global_init ([basic.start.dynamic]).
Test: cpp17/global_init_in_definition_order (with its .h).
