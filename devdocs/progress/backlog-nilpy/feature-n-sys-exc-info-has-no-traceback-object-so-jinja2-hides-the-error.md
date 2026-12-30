---
slug: feature-n-sys-exc-info-has-no-traceback-object-so-jinja2-hides-the-error
title: "sys.exc_info() has no traceback object, so jinja2 hides the error of a template"
track: N
type: feature
prio: 45
status: backlog
owner:
created: 2026-12-30
found-by: jinja2 on NilPy
tags: [nilpy, exceptions, libraries]
blocked-by:
summary: "sys.exc_info()[2] is None in a handler; jinja2 reads .tb_next of it, so an error in a template ends as AttributeError instead of UndefinedError"
---

jinja2 renders templates (inheritance, include, macro, filters, loops). An error
inside one goes through `jinja2/debug.py: rewrite_traceback_stack`:

    _, exc_value, tb = sys.exc_info()
    tb = tb.tb_next

Here `tb` is None, so the program sees "'NoneType' object has no attribute
'tb_next'" and not the UndefinedError or TemplateSyntaxError.

Enough for jinja2: an object with `tb_next` None, `tb_lineno`, and a `tb_frame`
with `f_code`, `f_globals`, `f_locals` (all may be empty); `e.__traceback__` and
`with_traceback` go with it. Real frames are a separate question for the owner.
Its `fake_traceback` also calls `code.replace(co_name=..)` on what compile() gave.
