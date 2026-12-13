# bug: a base of `class Outer<...>::Inner : public Sibling` was "expected a base class"

llvm IntervalMap.h:1573:

    template <typename KeyT, typename ValT, unsigned N, typename Traits>
    class IntervalMap<KeyT, ValT, N, Traits>::iterator : public const_iterator {

The body of a nested class defined outside its class already searched
the class (CtDInner[d] under Outer, the template scope as the alternate
chain), but the base clause was parsed in the definition's own scope, so
the sibling member const_iterator was not found (IntervalMap.cpp). A
qualified definition's bases are now parsed from the class's own scope.

Test: cpp17/qualified_nested_class_definition_base_is_a_sibling.
