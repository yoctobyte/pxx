---
title: "C++17: every std::atomic<T*> was an unresolved type, because the partial specialization declared first stayed in the chain"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. leveldb's skiplist.h (std::atomic<Node*> next_[1]) failed with 'member access on a non-class'. sizeof(std::atomic<long*>) was 4. libstdc++ 15's bits/atomic_base.h declares 'template<typename _Tp> struct atomic<_Tp*>;' and <atomic> defines it later. The definition was chained as a second partial specialization, and matching found the empty declaration first. A definition now unchains an undefined partial specialization with the same written arguments (CpUnchainDeclaredSpec). This never worked; pxx40 already failed. It exposed a separate leveldb db_impl.cc error (_S_select_on_copy: the _Rb_tree_impl instance's bases stayed dependent), which is being reduced. Test test/cpp17/leveldb_partial_spec_declared_first_tag_beside_function_braced_ctor_fit.cpp."
---
