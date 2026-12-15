---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a constructor inherited through `using Base::Base;` copied its by-value class arguments into the base instead of forwarding them as xvalues; cmake's all-pxx link referenced unique_ptr's deleted copy constructor (cmQtAutoMocUic.cxx)
---

# Inherited constructor copies its by-value arguments

pxx2 reported this from the all-pxx cmake link. `JobCompileUicT` takes
`JobCompileT (MappingHandleT, std::unique_ptr<std::string>)` through
`using JobCompileT::JobCompileT;`. The synthesized constructor called
`unique_ptr (const unique_ptr &)`, which is deleted and never defined.

[class.inhctor.init]/1 says the arguments are forwarded, as by
`std::forward<Args>(args)...`: a by-value parameter is an xvalue.
CxsMakeInherited (cxx_sema.inc) cast only rvalue-reference parameters.
It now casts class-typed by-value parameters to `T&&` too. A shared_ptr
argument is now moved as well, not copied, so the extra refcount bump is gone.

Test: cpp17/inherited_constructor_moves_its_by_value_arguments_to_the_base.
