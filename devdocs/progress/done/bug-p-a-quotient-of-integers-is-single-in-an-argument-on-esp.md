---
summary: "riscv32 and xtensa: n / 100 passed to a Double parameter, given to Exit, or stored in a Currency was divided in Single"
type: bug
prio: 60
track: P
status: done
---
# A quotient of integers is a Single in an argument

Where a Single is the natural real, a quotient of two integers takes the depth of its destination
(decide-esp-single-depth-division-into-a-declared-double). That was done for assignments only, and
not for a Currency: 595408123 / 100 arrived as 5954081.5. Parameters, `Exit(..)` and Currency
follow the same rule now. A quotient without a destination, as in `write(n / 100)`, stays a Single.

Found by small programs compared with fpc, 2027-01-01. Test:
`test_quotients_of_integers_as_doubles` (fails on riscv32 and xtensa only).
