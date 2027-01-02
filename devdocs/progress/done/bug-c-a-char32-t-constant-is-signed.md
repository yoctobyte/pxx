---
summary: "C: `U'a'` was an int, so `-U'a' > 0` and `-1 < U'a'` gave the wrong answer; char32_t is unsigned"
type: bug
prio: 30
track: C
status: done
---
# A char32_t constant is signed

`U'a'` has the type char32_t, an unsigned int. Also in v458. Test: `c_char32_constants_are_unsigned`. Left: `u'a'` is
an int where char16_t (unsigned short) is right, which shows only in sizeof and _Generic.
