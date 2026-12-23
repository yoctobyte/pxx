---
title: "C++17: std::regex does not compile: no viable function for __last_char.reset (_BracketState::_Type::_Class)"
status: open
area: cxx17-frontend
created: 2026-12-23
---

    #include <regex>
    int main () { std::regex re ("a+b"); return !std::regex_search ("caab", re); }

g++ compiles and runs it. pxx stops at regex_compiler.tcc:456, in a generic
lambda `[&]` of _M_expression_term: "no viable function for a call to `reset`".
The published compiler does too.
