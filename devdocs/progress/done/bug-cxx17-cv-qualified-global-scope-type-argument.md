---
title: "C++17: `const ::ns::T *` as a template argument: `const` is not a namespace or class"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. CpParseTemplateArgs probes each argument for a template template name with CpParseQualifier. At `const ::pr::M *` that loop took the keyword for a scope name followed by ::. CpParseQualifier no longer treats const / volatile (and the __ spellings) as names. googletest's IsAProtocolMessage (`is_convertible<const T*, const ::proto2::Message*>`) failed in every ninja test file. Test test/cpp17/cv_qualified_global_scope_type_argument.cpp."
---
