---
title: "C++17: a class holding a std::list<itself>::iterator lost the member, and its list nodes were 0 bytes (gcc pair-fusion.cc)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12; found as the only c36 census error. gcc's pair-fusion.cc has struct access_record { ...; std::list<access_record>::iterator place; }. Naming the iterator instantiates _List_node<access_record>, whose __aligned_membuf asks sizeof(access_record) while the class is still being parsed. (1) The regression, from 44763eaf75 (CxePrepHook installed while parsing): the constant evaluator prepped and laid out the incomplete class for good, so `place` was missing from the emitted struct. CxeSizeAlign now refuses only a class whose body the parser has open (CpOpenCls / CpClassIsOpen). A first version required cdfDefined, which closure classes never get; std::function of a lambda then lost sizeof(_Functor) (test function_of_a_lambda_sizes_the_closure; the cxx_e2e function probe caught it). (2) The older bug under it, present in c35 too (pair-fusion compiled but is aarch64-only code that never runs on x86): an array bound that cannot fold yet, `_M_storage[sizeof(_Tp)]`, kept the pattern's expression naming _Tp. Sema later evaluated it as 0: list nodes of 0 bytes, and a division by zero at run time. CxtArrayBound now keeps the bound substituted (CxiNode) for sema to fold once the class is complete. Tests test/cpp17/class_listing_itself_in_a_member_container_iterator.cpp and function_of_a_lambda_sizes_the_closure.cpp."
---
