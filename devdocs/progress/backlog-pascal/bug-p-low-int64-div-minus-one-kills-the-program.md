---
summary: "x86-64: Low(Int64) div -1 and mod -1 end in a raw SIGFPE that try..except cannot catch; fpc raises EDivByZero (EIntOverflow under Q+). Other targets wrap"
type: bug
prio: 25
track: P
status: open
---
# Low(Int64) div -1 kills the program

idiv traps on the one quotient that does not fit. Loud, so not urgent. A test for -1 beside the
test for zero (EmitDivZeroCheck) costs every division something; the constant divisor -1 can be a
negation for free. promocore.pas already guards its own divisions.
