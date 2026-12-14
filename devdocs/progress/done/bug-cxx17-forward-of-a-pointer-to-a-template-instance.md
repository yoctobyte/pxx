---
title: "C++17: std::function of a pointer to a class template instance had no viable forward"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "CxsResolvableArg resolved a template-id argument behind a pointer or reference only when it was dependent, so Fn<int, V<int> *> kept the written V<int> while the call's argument was a pointer to the instance. In the handler, std::forward<A> (a) found no viable candidate: std::function<bool (std::string *)> failed at std_function.h:292 (cmake's cmSystemTools.cxx). A pointer, reference or array of a concrete template-id is now resolved too."
---

Test: test/cpp17/forward_of_a_pointer_to_a_class_template_instance_through_a_function_handler.cpp
(g++ `7 7 1 se`; frozen latest-a37d39f9d5 has no viable forward).
