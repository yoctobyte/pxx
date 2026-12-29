---
slug: bug-n-an-import-inside-a-def-that-leads-back-to-the-package-loses-names
title: An import inside a def that leads back to the package loses names
track: N
type: bug
prio: 60
status: done
owner:
created: 2026-12-29
found-by: pxx nilpy (mutagen)
tags: [nilpy, imports]
blocked-by:
summary: "def File(x): from cy.asf import ASF, where cy/asf.py has from cy import FileType, stops the compile with an undefined variable"
---

## What happens

Python runs an import inside a def when the def is called: the package is
complete by then. Here the module is compiled where the def is, in the middle
of the package, and names that it imports are not there.

    # cy/__init__.py
    from cy._file import FileType, File
    from cy._tags import Meta
    # cy/_tags.py
    class Meta: n = 1
    # cy/_file.py
    class FileType: k = 2
    def File(x):
        from cy.asf import ASF
        from cy.ape import APE
        return ASF(x), APE(x)
    # cy/asf.py
    from cy import FileType
    from ._attrs import Uni
    U = Uni.TYPE                      # undefined variable (Uni)
    class ASF(FileType):
        def __init__(self, x): self.x = x, U
    # cy/ape.py
    from cy import FileType, Meta
    class APE(Meta):                  # unknown base class Meta
        def __init__(self, x): self.x = x
    # cy/_attrs.py
    class Uni: TYPE = 3
    # main
    from cy import File
    a, b = File(3)
    print(a.x, b.x, b.n, a.k)         # (3, 3) 3 1 2

Without `from cy import FileType` in asf.py, that module compiles. mutagen has this
shape: `mutagen/_file.py` imports every format inside `File()`.

## Direction

A module that only a def imports, and that leads back to a module in progress,
has to be compiled when the package is done, before the bodies of the defs.

## Fixed

Not by moving the compile of the module: `from cy import FileType` at the top of
a module of `cy` asks the module that `cy/__init__.py` itself has the name from
(`PySubFromOwnPkg` in pysub.inc). That one is read by then in CPython as well.
A module that reads a variable of the `__init__` itself at its top
(`version = ..`) runs its start-up code behind that of the package. commit PENDING-COMMIT.

## Log
- 2026-12-29 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
