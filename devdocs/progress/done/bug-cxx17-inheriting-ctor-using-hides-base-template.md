# bug: `using B::B;` makes B<...> "not a template" inside the derived class

Status: done

cmake's census: 266 of 496 C++ units stopped at cmListFileCache.h:173,

    class cmListFileBacktrace : public cmConstStack<cmListFileContext, cmListFileBacktrace> {
      using cmConstStack::cmConstStack;
      friend class cmConstStack<cmListFileContext, cmListFileBacktrace>;   // `cmConstStack` is not a template
    };

CpLookupBases maps any cdfCtor-flagged decl in a class scope to the class
itself (the injected class name: constructors are declared under the class's
name). An inheriting-constructor using is cdfCtor too, but under the BASE's
name, so `cmConstStack` looked up as cmListFileBacktrace. Now a cdfCtor using
whose name differs from the class's is skipped there, and the lookup goes on
into the bases, where the base's injected name names the template.

Test: test/cpp17/inherited_ctor_using_keeps_base_template_name.cpp.
