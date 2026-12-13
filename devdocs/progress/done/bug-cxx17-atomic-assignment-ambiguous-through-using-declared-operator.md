---
title: "C++17: `std::atomic<int> i; i = -1;` was ambiguous (using-declared base operator=, cv tiebreak)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. std::atomic<int> gets its operator= from __atomic_base<int> by `using __base_type::operator=;`, with both `operator=(T)` and `operator=(T) volatile`. CxoObjIcs bound the object to `cv B&` (the function's own class), a derived-to-base reference binding, and the tiebreak that prefers the less cv-qualified object never ran: 'ambiguous for operator=' in llvm's Statistic.cpp and raw_socket_stream.cpp (any integral or pointer atomic assigned). A base's member called on a derived object now takes the derived class as its implied object parameter's class ([over.match.funcs]/4, for a function a using-declaration brings in). Every other base candidate has the same derived-to-base step, so other rankings do not change. Test test/cpp17/using_declared_base_member_object_cv_tiebreak.cpp."
---
