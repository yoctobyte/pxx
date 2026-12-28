---
summary: "Units process and pipes"
type: bug
prio: 50
track: P
---

# Units process and pipes

**Status: fixed 2026-12-28 (dupwt).** TProcess, RunCommand, RunCommandInDir, CommandToList; TInputPipeStream, TOutputPipeStream. ExitStatus follows fpc: the exit code after WaitOnExit, the status word of waitpid when only Running saw the end. A child gets no other pipe ends. BaseUnix has fpSetPgid and fpGetPgid. Window options are kept and do nothing.
