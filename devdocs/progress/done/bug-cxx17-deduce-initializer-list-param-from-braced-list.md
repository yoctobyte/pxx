# bug: `std::max({a, b})` -- T not deduced for an initializer_list<T> parameter from a braced list

    #include <algorithm>
    int main() { constexpr unsigned long a = std::max({alignof(char), alignof(double)}); return (int)a; }

pxx: "no viable function for a call to `max`". [temp.deduct.call]/1: a
braced-init-list argument for a parameter `std::initializer_list<P>`
deduces P from each element.

llvm's AlignOf.h:26 `AlignedCharArrayUnion` (`std::max({alignof(T),
alignof(Ts)...})`, a pack expansion inside the list too) is the first error
after JSON.h in the 8 LLVMSupport units that include llvm/Support/JSON.h
(JSON.cpp, ARMAttributeParser.cpp, CodeGenCoverage.cpp, ...). With
`std::string` among Ts it fails earlier, at type_traits:3250
`__call_is_nt` ("the called expression is not a function").

Fixed by pxx in 651f19ccab (fmt6).
