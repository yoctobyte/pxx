---
summary: "Pascal: `QWord(1) - 2` between constants was 18446744073709551615; fpc gives -1"
type: bug
prio: 40
track: P
status: done
---
# A QWord constant that goes below zero wrapped

fpc computes constants with their sign: `const N = QWord(1) - 2` is -1 and `Q - 2 < 0` is True for a constant Q. The
QWord in the expression made the whole of it unsigned, both in a `const` section and in a statement. A sum stays
a QWord in fpc as well (`QWord(3) + -4`), and with a variable in the expression both wrap, as before. Also in v458. Test: `test_qword_constants_below_zero`.
