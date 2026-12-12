---
title: "C++17: cmake's cmjsoncpp json_value.cpp never finishes (>15 min, 8 GB): class substitution redoes work"
status: backlog
owner: claude-pxx
area: cxx17-templates
created: 2026-12-12
---

Reported by pxx2 from the cmake census, on 908c403d3c and on 24f03dd556
(pragmas stripped). Source:
/data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_value.cpp,
flags /data/tmp/testtmp/my3/cm/jv.flags plus the system flags, `--cxx17 -c
-fno-exceptions -fno-rtti`. Run under a memory cap.

Fewer than 5,000 class instances in 4 min: not an instance explosion.
Stack samples at 60 s and 150 s cycle:

    CxtInstantiateClass <- CxeArgEntity <- CxtSubstType0 <- CxtCloneMembers
      <- CxtPushEnclosing <- CxtInstantiateClass <- CxtDependent <- CtTySpecial
    (also CxtBound <- CxtNestedInstance)

Hashing CxtSpecialize's linear lookup did not help (pxx2's patch at
/data/tmp/testtmp/my3/cm/spec-hash.patch).
