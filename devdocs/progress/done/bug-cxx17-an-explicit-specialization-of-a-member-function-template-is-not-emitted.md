---
title: "C++17: an explicit specialization of a member function template, defined out of class, is not emitted"
status: done
area: cxx17-frontend
created: 2026-12-23
---

    struct J {
      int kind;
      template <typename T> T get () const;
    };
    template <> int J::get () const { return kind; }
    template <> double J::get () const { return kind * 1.5; }
    int main () { J j {4}; std::printf ("%d %.1f\n", j.get<int> (), j.get<double> ()); }

g++: `4 6.0`. pxx (master 91c1a320b1) compiles and links, then the run
fails: `symbol lookup error: undefined symbol: _ZNK1J3getIdEET_v` (the
int one too, whichever is called first). The call is mangled right and
resolved to the specialization; its body is never emitted (likely not a
CxsAnalyze root / not marked used, or emitted under the primary's
pattern only).

Repro: /data/tmp/fmt-try/es.cpp. Found while writing
test/cpp17/copy_init_from_another_class_takes_its_conversion_function.cpp
(nlohmann json uses tag dispatch instead, so json is not affected).

Fixed 2026-12-23: the second specialization was merged into the first by
CpDeclare's "no overload on return type alone" rule (cxx_parse_decl.inc).
Test: test/cpp17/explicit_specializations_of_a_member_template_differ_in_return_type.cpp
