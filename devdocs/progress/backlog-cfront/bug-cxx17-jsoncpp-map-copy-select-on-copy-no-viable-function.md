---
title: "C++17: jsoncpp json_value.cpp: copying std::map<CZString, Value> finds no viable _S_select_on_copy"
status: open
owner: claude-pxx
area: cxx17-templates
created: 2026-12-12
summary: "After the substitution runaway fix, cmake's cmjsoncpp json_value.cpp stops with `no viable function` for __alloc_traits::_S_select_on_copy in the std::map<CZString,Value> copy (Value::dupPayload). Needs an earlier OStringStream use (the alias-allocator basic_ostringstream) to show; not yet reproduced standalone."
---

Source: /data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_value.cpp
(flags as in done/bug-cxx17-cmake-jsoncpp-json-value-substitution-runaway.md).

Partial reduction: json_value.cpp's first 49 lines, a static
JSON_ASSERT_MESSAGE use (OStringStream), then dupPayload's
`value_.map_ = new ObjectValues(*other.value_.map_);`. Without the
OStringStream use, the map copy compiles.
