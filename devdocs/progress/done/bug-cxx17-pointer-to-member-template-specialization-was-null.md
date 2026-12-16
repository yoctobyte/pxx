---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: &S::g<1> of a non-static member function template was a null pointer to member
---

CxsUnary types &C::m as a pointer to member when m is a non-static member function, but a template-id names the template and CxsTemplateIdArg leaves member templates alone: `&S::g<1>` stayed an untyped template name, and converting it to `int (S::*)() const` made the null member pointer. Calling through it jumped to address 0 (runtime error 216). The specialization is now made there and typed as a pointer to member. llvm concat_iterator::get's `{&concat_iterator::getHelper<Ns>...}`.

Test: cpp17/pointer_to_member_function_template_specialization_calls_it.
