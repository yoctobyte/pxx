---
slug: bug-cpp17-decltype-in-instantiated-bodies
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: decltype(e) inside a function template body stayed the pattern's node (sstream basic_string.h:1883)
status: done
---

# decltype(e) in an instantiated body

`CxtSubstType` had no `ctkDecltype` case. While a function body is being
instantiated it now clones e with `CxiNode` and asks sema for its type
(`CxtDecltypeOf` = `CxsDecltypeIn`, names looked up from the instantiated
scope), so `isp<decltype(id(a))>` picks its partial specialization. Outside a
body instantiation the type stays decltype, as before.

Row: cpp17/template_defaults_sfinae.
