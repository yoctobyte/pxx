---
title: "C++17: G<decltype (y)>::inv<3> (4) parsed as a comparison"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. A decltype type is dependent while parsing (CtIsDependent), so a qualifier with a decltype argument went the dependent way, where `name <` compares unless `template` was written: `G<decltype (y)>::inv<3> (4)` failed in plain code with invalid operands to `<`. CpParseIdExpr now looks the name up in the qualifier's primary template; a member template there makes `<` open template arguments. A non-template member still compares. Found while reducing std::variant. Test test/cpp17/member_template_through_decltype_qualifier.cpp."
---

Found while reducing the std::variant gaps (see
bug-cxx17-std-variant-visit-and-construction). The fix is in
compiler/cxx_parse_expr.inc CpParseIdExpr, at the `sc = -2` arm.
