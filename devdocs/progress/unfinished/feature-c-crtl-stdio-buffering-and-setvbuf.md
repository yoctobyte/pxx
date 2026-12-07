---
track: C
prio: 55
type: feature
blocked-by: []
summary: "STATE 2026-12-07 (claude-pxx): the WRITE half for fopen/fdopen/popen streams on a descriptor above 2 is DONE -- a 4 KB write buffer, flushed by fflush (and fflush(NULL)), fclose, seeks, a read on the same stream, setvbuf(_IONBF) and exit; ftell counts pending bytes. Those streams cannot interleave with Pascal writeln, which writes fd 1/2 itself, so this needed no flush registry. 30,014 write(2) -> 34 for a 200x150 PPM written a pixel per fwrite (reported by the Rainyday session). Guard: test/c_crtl_fopen_writes_are_buffered.c. setvbuf _IOFBF/_IOLBF, setbuf and setlinebuf are honoured on those streams (2026-12-07, line mode writes to the last newline as glibc does). WHAT REMAINS: stdout/stderr, which still write through and still refuse _IOFBF/_IOLBF (the writeln ordering and the flush registry below); c_crtl_setvbuf_is_honest still holds for them."
status: unfinished
owner: 
---

# Buffered `FILE` writes, a real `setvbuf`, and the flush registry

Implements the C half of
`decided/decide-settextbuf-needs-buffered-text-io-or-stays-missing.md`.

## The two defects

**Unbuffered.** Every write path calls `__pxx_write` directly:

```c
int fputc(int c, FILE *stream) {
  char ch = (char)c;
  if (__pxx_write(stream->fd, &ch, 1) < 0) { stream->err = 1; return -1; }
```

One syscall per character for any `putchar`/`fputc` loop. `fwrite` and `fputs`
pass whole buffers through, so the exposure is loop-shaped code rather than
`printf`-shaped — **the win is unmeasured; measure it before pricing this
higher.**

**A lying stub.** `lib/crtl/src/stdio.c:1051`:

```c
int setvbuf(FILE *stream, char *buf, int mode, size_t size) { (void)stream; (void)buf; (void)mode; (void)size; return 0; }
```

Accepts a caller-supplied buffer, ignores it, reports success. A C caller that
checks the return is told its buffer was adopted when it was not — the lifetime
lie the `SetTextBuf` ruling rejected, already shipped here with the opposite
answer.

## The work

- Give `struct PxxCrtlFile` a buffer (pointer + size + position, so `setvbuf`
  can point it at caller memory), and route `fputc`/`putc`/`putchar`/`fputs`/
  `fwrite`/`printf` through it.
- Buffering policy is C99 §7.19.3p7 and it is normative, not a preference:
  stderr not fully buffered; stdout line-buffered when it refers to an
  interactive device; fully buffered otherwise.
- `setvbuf` honours `_IOFBF`/`_IOLBF`/`_IONBF` and the caller's buffer, and
  returns nonzero when it cannot. `setbuf` follows from it.
- Flush on `fclose`, on `exit`, and on the abnormal-exit path.

## The flush registry — do not skip this half

Today ordering between Pascal `WriteLn` and C `printf` is correct *only*
because both sides are unbuffered. Buffering either side alone reorders output
inside a single program. Register a flusher per destination; before writing into
your own buffer, flush any other registered dirty buffer for that destination.
O(N) in live streams, no direct reference between `lib/crtl` and `lib/rtl`, and
a null check when only one is linked.

With the C policy above, the registry only has to handle the **same-fd** case;
two descriptors onto one terminal would need `fstat` plus `st_dev`/`st_ino`
comparison and the policy removes the need.

Land in step with `feature-b-buffered-text-io-and-settextbuf`.

## Gate

C tests + self-host + cross. Add a mixed-frontend repro: a Pascal `WriteLn` and
a C `printf` alternating into a pipe, asserting order. Nothing covers that
today, and it is the property this pair of tickets can break.

## RELEASE-RISK: SILENT-WRONG

The program compiles, runs, and is WRONG with no diagnostic — so a user cannot
discover it from a message and cannot work around what they cannot see. Marked
2026-09-06 for the beta 0.1 release sweep; a beta may ship known REFUSALS, but
an unenumerated silent-wrong is the class it must not ship.

The SILENT-WRONG half is `setvbuf`, not the missing buffering: `lib/crtl/src/stdio.c` defines it as `{ (void)stream; (void)buf; (void)mode; (void)size; return 0; }` -- it discards every argument and returns 0, which C99 7.19.5.6 defines as SUCCESS. A caller that correctly checks the return is told its buffering request was honoured when nothing happened. Unbuffered output on its own is slow, not wrong; a stub that reports success is the dishonest-stub shape.

## 2026-09-24 (frankS): setvbuf made honest; buffering left, with the reason

Found in working/ held by franks-ab, an earlier incarnation of this checkout's
seat; last touched 2026-09-06. working/ is excluded from every ranked queue, so
it had been invisible for 18 days. Parked back to the backlog with this state.

setvbuf, new behaviour (lib/crtl/src/stdio.c): `_IONBF` gives 0, `_IOFBF`,
`_IOLBF` and invalid modes give -1. Control: with the old stdio.c the fixture
differs. The expected values are crtl's, not gcc's, because glibc buffers and
answers 0 to every valid mode. That is the honest divergence.

The buffering half is NOT done. It needs the Track A writeln hook described
in feature-b-buffered-text-io-and-settextbuf ("WHOEVER TAKES THE WRITE SIDE,
READ THIS FIRST"), or a scope limited to fopen'd FILEs. Either way, measure the
win on a putchar loop first.

## Parked 2026-09-24

setvbuf fixed; buffering needs the Track A writeln hook, see summary

**Before resuming:** read the reason above, then the ticket body. If the reason does not tell you what would make this worth picking up again, establishing that is the first step -- a park is a handoff to a stranger who may be you.

## 2026-11-19 (pxx2): the READ half is done

Reads from fopen/fdopen/popen streams are now buffered (4 KiB); see
`done/feature-c-crtl-stdio-read-buffer.md`. An fgetc loop over 10 MB went
from 18.2 s to 0.32 s. stdin stays unbuffered for the same interleaving
reason this ticket gives for stdout: Pascal ReadLn reads fd 0 itself.
Before any write, a stream gives its unread bytes back to the fd, so a write
buffer added here later must keep that order: drop the read buffer first,
then buffer the write. What remains here is the write half and the flush
registry, unchanged.

## 2026-12-07 (claude-pxx): the write half, for streams that are not fd 0-2

The NEXT STEP's second option, taken: buffer only what cannot interleave with
writeln. Reported by the Rainyday session (NNT writes a PPM with
`fwrite(buf, 3, 1, f)` per pixel): 30,002 write(2) where glibc makes 3.

- `lib/crtl/src/stdio.c`: `wbuffered`/`wbuf`/`wlen` in the FILE. fopen and
  fdopen (so popen) set `wbuffered` for a descriptor above 2; freopen
  recomputes it, never for the std streams. `__crtl_fdwrite` buffers, and
  writes straight through what does not fit.
- Flushed by: fflush (one stream, or every one for NULL), fclose (a lost
  buffered write is fclose's error), fseek/fseeko/rewind, any read on the
  same stream (rfill, fread, fgetc), setvbuf(_IONBF), freopen, and exit.
  ftell/ftello add what is pending.
- Exit: an atexit handler registered at the first buffered write flushes
  every stream and then turns buffering off, so a handler that runs after it
  and writes a stream still reaches the file. Both exit paths (exit() and a
  return from main) drain that one list (lib/rtl/pxxcio.pas).
- Read order as the 2026-11-19 note asks: a write still drops the read
  buffer first.

Measured: the reporter's shape is 34 write(2) (gcc's binary: 28), output
byte-identical to gcc's. The existing fopen-writing C tests (c_crtl_fscanf,
c_crtl_read_buffer, cfileops, cdup, cchown, cmknod_truncate, cstat_fields,
crtl_libc_oracle, c_gnu_limits_and_syscalls, crtl_atexit) match gcc, and
cfile_stdio_b87, c_crtl_setvbuf_is_honest and the c_shared_runtime rows
match their expected files.

Not done: stdout/stderr, and setvbuf's _IOFBF/_IOLBF (still refused,
honestly). Same caveat as glibc: a buffered stream's bytes are not in the
file until a flush, so a program that forks or calls _exit with unflushed
writes behaves as it would under glibc, not as it did here.

## 2026-12-07 (claude-pxx): setvbuf's modes on the streams that buffer

- `setvbuf(f, buf, _IOFBF|_IOLBF, size)` returns 0 and selects that mode on a
  stream fopen/fdopen/popen made on a descriptor above 2. stdin, stdout,
  stderr, descriptors 0-2 and memory streams still answer -1: they write
  through, for the writeln reason above. The caller's buffer and size are not
  used (C: the array "may be used"); the stream keeps its own 4 KB.
- Line mode (`wbuffered = 2`): each write sends everything up to the LAST
  newline and keeps the tail pending, which is what glibc does and what a
  reader of the file can see.
- `setbuf(f, NULL)` is now `_IONBF` and `setbuf(f, buf)` is `_IOFBF`, per C11
  7.21.5.5. It was a no-op: once fopen streams buffered, a program that asked
  for an unbuffered file with `setbuf(f, NULL)` got a buffered one. Measured:
  0 bytes on disk after `fputs("xyz")`, glibc 3. `setlinebuf` is `_IOLBF`.
- Test: test/c_crtl_setvbuf_modes_on_a_file.c reads the file back through a
  second descriptor after each step; its .expected is glibc's output, and with
  master's stdio.c 8 of its 12 lines differ.
- Not compared: glibc writes through a 64-byte caller buffer even with no
  newline (measured); the test checks only the return code with a caller
  buffer.
