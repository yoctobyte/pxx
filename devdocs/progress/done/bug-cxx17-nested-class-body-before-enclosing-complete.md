# bug: a nested class's member bodies were parsed before the enclosing class was complete

A member function body of a nested class is a complete-class context of the
enclosing class as well ([class.mem]). pxx replayed a class's deferred
bodies when that class closed, so a nested class's bodies ran while the
enclosing class was still open: llvm APFloat's `union Storage` constructor
template calls `usesLayout<IEEEFloat> (Semantics)`, a member template
APFloat declares later, and `<` was taken as a comparison (APFloat.h:945,
"node kind 76", 2 LLVMSupport units).

A class nested (lexically) in a class still open now leaves its deferred
bodies to the outermost open class, which replays them all when it closes.

Test: cpp17/nested_class_body_sees_later_enclosing_members.
