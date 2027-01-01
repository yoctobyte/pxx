# One protected region per generator step instead of one per statement

- **Type:** feature (size and speed), Nil Python
- **Opened:** 2027-01-01

SLProt (compiler/pasparser_stmt.inc) wraps every statement of a `try` in a
generator or a coroutine in an AN_TRY_EXCEPT of its own: about 200 bytes and a
setjmp for each. `Connection.send` of websockets has 2632 of them, 530 KB of
its 890 KB.

One try around the step would do: a local says which region is running (set
where the lowering enters or leaves one), the handler puts the exception in the
variable of that region and goes to its label through the dispatch at the
start of the step. The locals are in the frame, nothing has to be restored.

The saves of the locals are shared already (SLTail, 2027-01-01: that routine
went from 1.5 MB to 0.9).
