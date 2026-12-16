---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: explicit template arguments were lost when instantiating one ran another deduction
---

CxtDedStart fills the global CxtDed* slots from the explicit arguments one at a time, making each type argument's instance (CxtConcreteType) as it goes. Instantiating S<int> with a default `bool = std::is_trivially_destructible<T>::value` resolves libstdc++'s is_destructible test, a function template deduction that resets those slots; the next explicit argument went into the inner deduction's. Tester<S<int>, false> () had no viable candidate (llvm TypeTraitsTest's TrivialityTester<SmallVector<int>, false, false>). The explicit arguments are now resolved, and their instances made, before the slots are set up.

Test: cpp17/explicit_template_arguments_survive_a_deduction_run_while_one_is_instantiated.
