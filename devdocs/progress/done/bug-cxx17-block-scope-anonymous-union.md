# bug: members of a block-scope anonymous union were not declared

llvm SHA1::final / SHA256::final:

    union {
      std::array<uint32_t, HASH_LENGTH / 4> HashResult;
      std::array<uint8_t, HASH_LENGTH> ReturnResult;
    };
    static_assert(sizeof(HashResult) == sizeof(ReturnResult));
    final(HashResult);

"`HashResult` was not declared" (SHA1.cpp:284, SHA256.cpp:264). Only a
class-scope anonymous union was handled (an unnamed field plus lookup
through CpAnonMemberField). At block scope CpParseSimpleDecl now declares
an unnamed variable `__anon_<u>` of the union, and each member name as a
reference initialized with `__anon_<u>.member`, the way structured
bindings are lowered; sizeof and & of a reference see the member. Works
for `static` unions and inside templates. Nested anonymous members of the
union are not flattened.

Test: cpp17/block_scope_anonymous_union_members.
