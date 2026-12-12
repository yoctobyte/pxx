---
title: "C++17: `this->B<T>::f(...)` dropped its qualifier, and std::shared_ptr's move assignment recursed until the stack overflowed"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12; found under ninja's googletest (MatcherBase holds a std::shared_ptr). `a = std::shared_ptr<X>(new X(5))` and `p = std::move(t)` crashed at run time on master. std::shared_ptr's operator=(shared_ptr&&) forwards with `this->__shared_ptr<_Tp>::operator=(std::move(__r))`. The member-access parser copied the parsed name's qualifier scope (CtNQual) but not CtNType2, where a dependent or specialization qualifier is kept. The qualifier was lost, the name was looked up in the object's class, and shared_ptr's own operator= called itself. The parser now copies CtNType2. CxsMember resolves the qualifier the way CxsName does: a dependent one (-2) to the substituted class, a specialization to its instance's scope, which CxsInstanceScope maps. It writes the scope back to CtNQual, so the call stays non-virtual (CtNIVal 2). The same change fixes `e.PT<int>::operator=(...)` outside a template, which had found no viable function in the pattern. Test test/cpp17/qualified_member_through_a_specialization_and_shared_ptr_move.cpp."
---
