---
track: P
prio: 8
type: compat
blocked-by: []
status: backlog
owner: unassigned
found: 2026-12-10
found-by: claude-pxx, owner decision via poke
summary: "x.Free nils the variable in pxx; FPC leaves it dangling and has FreeAndNil for that. The owner decided 2026-12-10 to keep pxx's behaviour, and asked for a ticket to CONSIDER whether a strict-FPC mode should cover deviations like this one. Not to build now. Measured: after x.Free with y := x, pxx prints Assigned(x)=FALSE, Assigned(y)=TRUE; FPC 3.2.2 prints TRUE TRUE."
---

# Consider: should `--strict-fpc` keep the variable after `x.Free`?

**Owner decision, 2026-12-10 (via poke):** "x.Free nils the variable: keep it.
Add a compatibility note: FPC leaves the variable dangling and has FreeAndNil
for this, and a programmer testing Assigned after Free expects FPC's
behaviour. File a ticket to consider a strict-FPC mode for deviations like
this one (not to build now)."

The note is in `docs/getting-started/from-fpc.md` ("What gives a different
answer") and `devdocs/dev/pascal-dialect-divergences.md`. This ticket is the
"consider" part.

## Measured

```pascal
program fr;
{$mode objfpc}
type TA = class end;
var x, y: TA;
begin
  x := TA.Create; y := x;
  x.Free;
  writeln(Assigned(x), ' ', Assigned(y));
end.
```

| | output |
| --- | --- |
| FPC 3.2.2 | `TRUE TRUE` |
| pxx | `FALSE TRUE` |

pxx desugars `obj.Free` to `if obj <> nil then begin obj.Destroy; FreeMem(obj);
obj := nil end` (`compiler/pasparser_stmt.inc`, GenMakeFreeObject; the field
form is beside it). Only the variable that `Free` was called through is
nilled. Copies such as `y` still dangle in both compilers.

## The question

`--strict-fpc` already pins some deviations to FPC's answers (shift widths;
see [[compat-pascal-the-strict-fpc-flag-family-is-incomplete]]). Should it
also drop the `obj := nil`?

- **For:** a program ported from FPC that tests `Assigned(x)` after `x.Free`,
  and means "was it ever created", changes behaviour under pxx.
- **Against:** code that relies on the variable dangling is reading a freed
  object, and FPC gives FreeAndNil for exactly that. The pxx answer is the
  safer one, and no correct FPC program reads `x` after `x.Free`, except
  through `Assigned`.

Decide whether the strict family should cover behavioural deviations like
this one, or only arithmetic and naming ones. Then, if yes, add the flag
beside the others in `EnableStrictFpc`.
