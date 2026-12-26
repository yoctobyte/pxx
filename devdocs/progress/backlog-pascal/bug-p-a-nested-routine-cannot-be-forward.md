---
summary: "procedure B; forward; among nested routines is refused: nested routine: expected begin"
type: bug
prio: 35
track: P
---

Two nested routines that call each other need it. The frame that overloads share
(LiftFrameNm) fits: every routine from the forward to the body takes the same
frame, their names are mangled and their calls rewritten at the forward, and the
forward itself goes, since all headers are known before any body is compiled.
