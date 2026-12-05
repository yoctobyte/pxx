---
slug: feature-p-date-and-time-include-macros-in-utc
title: "{$I %DATE%} and {$I %TIME%}: implement them, in UTC"
track: P
prio: 30
type: feature
status: done
created: 2026-11-26
found-by: owner decision, filed by claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "UNBLOCKED by the owner 2026-11-26: 'localisation a solved issue but you can keep utc for now'. %DATE%/%TIME% are refused today (bug-p-compile-time-info-macros-are-not-implemented-and-silently-yield-zero) because local-vs-UTC was undecided. Decision: UTC. Needs a host clock on both build paths plus civil-from-days. fpc's are local time, so the strings can differ from fpc's by the zone offset; that is the chosen difference. SOURCE_DATE_EPOCH winning for reproducible builds is still open and would be the natural second step."
---

# %DATE% and %TIME% in UTC

The refusal and its reason are in
`done/bug-p-compile-time-info-macros-are-not-implemented-and-silently-yield-zero.md`.
Format as fpc: `%DATE%` is `YYYY/MM/DD`, `%TIME%` is `HH:MM:SS`. Test with a
fixed clock (or SOURCE_DATE_EPOCH, if that is done in the same change) so the
expected output is stable.

## Done 2026-12-05 (claude-dupwt)

elfwriter.inc PasBuildClock: SOURCE_DATE_EPOCH when set (digits only;
anything else is an error naming it), else the host clock: FpTime under
the FPC build, clock_gettime(CLOCK_REALTIME) by raw syscall under self-host
on x86-64 (228) and aarch64 (113). Other self-host hosts refuse with
"set SOURCE_DATE_EPOCH". It uses Hinnant's civil-from-days and is read once
per compilation, so %DATE% and %TIME% agree. The output is fpc's format, in UTC.

Test test/test_p_include_date_time_utc.pas, rows infomacro_dt0..3 (epoch
0, leap day 2000/02/29, 2025/12/05 10:30:45, 2099/12/31 23:59:59) and
infomacro_dtbad. They replace the infomacro_date row that checked the
refusal.
