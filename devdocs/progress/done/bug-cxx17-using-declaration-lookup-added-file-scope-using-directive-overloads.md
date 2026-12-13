---
title: "C++17: a call found through a using-declaration also took the overloads of every file-scope using-directive"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxsWithUsingOverloads adds, to an unqualified function name's overload set, the same-named functions of namespaces nominated by using-directives between the use and the scope where lookup found the name. It took that scope from the using-declaration's target (std for llvm ADL.h's `using std::begin;` in llvm::adl_detail), not from the declaration itself. std is no ancestor of the use, so the walk ran to the file scope and added yaml::begin from YAMLParser.cpp's `using namespace yaml;`. llvm::append_range's adl_begin then found begin ambiguous and was not viable: YAMLParser.cpp escape() and YAMLTraits.cpp (STLExtras.h:2156 / :1922). The stop scope is now the found declaration's own scope. YAMLTraits now stops at VersionTuple.h:177 (pxx2's HashBuilder friend fix); YAMLParser at :731 basic_string(count, char), a separate bug (ticket by pxx2). Reduced by pxx2 to a 768-line cut, then here to YAMLParser.h plus two global using-directives. Test test/cpp17/using_declaration_lookup_ignores_file_scope_using_directives.cpp."
---
