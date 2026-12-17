---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: `static_cast<long double>((std::numeric_limits<F>::max)()) < ...` did not fold (CxeEvalF had no call arm), and a class template instance's member template body called the pattern's member template, whose specialization knew no class arguments; nlohmann unit-allocator had no viable set_chars_read
---

# Floating limits in an instance's member template did not fold

    template <class F> struct rd {
      template <class N> void run () { set (std::integral_constant<bool, may_overflow<N> ()>{}); }
      template <class N> static constexpr bool may_overflow () {
        return static_cast<long double> ((std::numeric_limits<F>::max) ()) <
               static_cast<long double> ((std::numeric_limits<N>::max) ()); }
    };

Two misses (cxx_constexpr.inc):

- CxeEvalF evaluated literals, casts and arithmetic, but not a call. Now
  CxeEvalFCall handles a constexpr function of no arguments whose body is
  one return statement (numeric_limits<T>::max (), `return __FLT_MAX__;`),
  with a parenthesized callee unwrapped.
- CxeCallee took the pattern class's member template. Its specializations
  are keyed by their own arguments only, so rd<float>::run<double> and
  rd<double>::run<float> shared them. CxeScopeInstanceMember maps it to the
  bound instance's member (CxtBoundInstance), or with nothing bound to the
  instance the evaluation scope is in.

Row: cpp17/a_member_template_folds_floating_limits_of_its_own_class_instance.
