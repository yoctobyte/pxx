---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a member brought in by a using-declaration in an intermediate base kept its own class as the implied object parameter
---

[namespace.udecl] makes a base's member brought in by `using BaseT::operator-;` a member of the class with the using-declaration for overload resolution. CxoObjIcs did that only when the using-declaration was in the object's own class. In llvm's pointee_iterator, `using BaseT::operator-;` is in iterator_adaptor_base: facade's `operator- (difference_type)` bound the object as the less derived class, the adaptor's `operator- (const DerivedT &)` won that parameter, facade's won the argument (`I - 1`, a standard conversion against the forwarding constructor), and the call was ambiguous (llvm IteratorTest:207). CxoUsingClassFor walks from the object's class up to the member's and takes the most derived class with the using-declaration.

Test: cpp17/using_declaration_in_an_intermediate_base_gives_the_member_that_class_object_parameter.
