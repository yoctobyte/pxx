# Pascal dialect divergences from FPC — deliberate, decided, do not re-file

The sibling of `nilpy-semantics-divergences.md`, for Track P / Track A.

**Read this before filing a "pxx disagrees with FPC" ticket.** Everything on this
page is a divergence the owner has *decided*, with the ticket that decided it.
A differential run rediscovers these every time — that is what
`bug-t-fpc-probe-reports-the-deliberate-shl-deviation-as-new` is about — and each
rediscovery costs a session an hour before it finds the decision.

The rule for adding a row: it belongs here only once a `decide-*` ticket has been
**resolved**. An unexplained disagreement is a bug ticket, not a row here.

**WHY these exist at all** — worth knowing before you read a row as a compatibility
failure. Owner, 2026-08-27: *"us being 'lax' is not intended to be incompatible.
it is more because of the odd design goal of pxx where we intend to be
cross-language."* Pascal is what the compiler and the RTL are written in, so it
must be expressive enough to serve **every other frontend's runtime**. A
restriction that is harmless in a Pascal-only world can be exactly what stops the
RTL expressing another language's semantics. So the question a divergence answers
is *"does this restriction serve a cross-language substrate, or is it an accident
of Pascal's own history?"* — not *"does FPC do it?"* Full reasoning:
`frontend-compat-philosophy.md`.

Note also what the divergences are **not**: FPC-compatible code still compiles.
These widen what is accepted; they do not reject anything FPC accepts.

---

## Shift width: `shl` / `shr` on a declared 32-bit operand

Decided in `devdocs/progress/decided/decide-shift-operator-promotion-width.md`
(2026-08-10), implemented 2026-08-11. **Default dialect: shifts happen at NATIVE
width, fold and runtime alike, with no truncation.** `--strict-fpc` reproduces
FPC exactly, asymmetry and all.

Measured against fpc 3.2.2, x86-64, `-O1` (re-measured 2026-08-21; rows 2, 3 and
9 were NOT in the decision's own table and are the ones a differential trips
over first, because they need no unary minus and no 40-bit count):

| # | expression | FPC | pxx default | pxx `--strict-fpc` |
| --- | --- | --- | --- | --- |
| 1 | `-a shr 1` (a: Integer = 8) | 9223372036854775804 | same | same |
| 2 | `a shr 1` (a: Integer = -8) | 2147483644 | **9223372036854775804** | 2147483644 |
| 3 | `a shr 4` (a: Integer = -8) | 268435455 | **1152921504606846975** | 268435455 |
| 4 | `c shr 1` (c: Cardinal) | 2147483644 | same | same |
| 5 | `q shr 1` (q: Int64 = -8) | 9223372036854775804 | same | same |
| 6 | `(-8) shr 1` (const) | 9223372036854775804 | same | same |
| 7 | `a shl b` (8 shl 40, both vars) | 2048 | **8796093022208** | 2048 |
| 8 | `1 shl 40` (const) | 1099511627776 | same | same |
| 9 | `a shl 31` (a: Integer = 1) | -2147483648 | **2147483648** | -2147483648 |

Row 1 vs row 2 is the trap that makes this look like a bug: FPC's own answer
*changes* depending on whether the operand is `-a` or a variable holding a
negative value, because in FPC the unary minus is what promotes, not the shift.
The decision's table recorded only row 1, so the plain-variable rows read as
undocumented regressions.

Rows 7 and 9 are FPC masking the shift count to 5 bits at 32-bit width — a wart
its own constant folder contradicts (row 8), which is exactly why the default
dialect does not copy it.

`--strict-fpc` was verified on 2026-08-21 to reproduce **all nine rows** exactly.
So the escape hatch works: code that needs FPC's arithmetic has it, and the
default keeps the property that widening never loses information.

**Not a divergence, and still a bug if you see it:** anything where pxx *loses*
information a declared type carries, or where the two disagree at Int64 or at
Cardinal width (rows 4 and 5 agree today and must keep agreeing).

---

## Assertions: on by default here, off by default in FPC

`Assert(False)` raises `EAssertionFailed` in pxx and is a no-op in FPC unless
`-Sa`. With `-Sa` the two agree line for line, so this is purely a default.

**Status: DECIDED 2026-08-25, NOT implemented.**
[[decide-assertion-default-vs-fpc]] resolved to **option 3 — implement
`{$ASSERTIONS}` / `{$C±}` / `-Sa`, default ON** — derived from the dialect
contract rather than chosen: an extension must be available by default *and*
disabled under the strict family, and only option 3 keeps both clauses.

The behaviour above is therefore still exactly what a differential run sees —
nothing in `lexer.inc` implements the directive yet — but the open work is
**implementation, not decision**, and it is claimable now:
[[feature-p-assertions-directive-and-position]] and
[[feature-p-assertions-switch-and-strict-default]], both in `backlog/`. The
message format was settled separately in
[[decide-assertions-directive-and-message-format]].

> Corrected 2026-08-30 (frankD). This read *"NOT yet decided —
> `decide-assertion-default-vs-fpc` is open"* five days after it was decided. The
> observable had not changed, which is exactly why nobody noticed: the sentence
> was right about what a differential run sees and wrong about what anyone needs
> to do next. **A question recorded as open when it has been answered is a
> decision that cannot be made** — the reader routes it to Track U instead of to
> the two feature tickets that are sitting claimable in the backlog.

## `Abs` / `Sqr` of a 32-bit Integer: native width, same as shifts

Measured 2026-08-22 (`fpc -Mobjfpc -O1` 3.2.2 vs pxx `80bbe2f38`). Same rule as
the shift section above, reached independently: **pxx evaluates at native width
and does not truncate to the operand's declared type.**

| expression (`i: Integer`) | FPC | pxx default | pxx `--strict-fpc` |
| --- | --- | --- | --- |
| `Abs(i)`, `i = Low(Integer)` | -2147483648 | **2147483648** | 2147483648 |
| `Sqr(i)`, `i = Low(Integer)` | 0 | **4611686018427387904** | 4611686018427387904 |
| `Sqr(i)`, `i = 65536` | 0 | **4294967296** | 4294967296 |
| `i * i`, `i = 65536` | 4294967296 | same | same |
| `-i`, `i = Low(Integer)` | 2147483648 | same | same |
| `Abs(sm)`, `sm = Low(SmallInt)` | 32768 | same | same |
| `Abs(q)`, `q = Low(Int64)` | -9223372036854775808 | same | same |

Read the table as a whole and FPC's own rule is visibly inconsistent, which is
why the default stays ours:

- `i * i` **widens** to Int64, so 65536*65536 is 4294967296 — but `Sqr(i)`,
  which means the same thing, keeps Integer and answers **0**. Nobody writes
  `Sqr(65536)` intending zero.
- `-i` widens (that is the same unary-minus promotion the shift ticket's
  row 1 turns on), but `Abs(i)` does not — so `-Low(Integer)` and
  `Abs(Low(Integer))` differ in sign in FPC and agree in pxx.
- The narrower and wider types are not affected either way: `Abs(SmallInt)`
  promotes to Integer in both, `Abs(Int64)` wraps in both. Only the exactly
  32-bit case diverges, which is the same shape as rows 2/3/9 of the shift
  table.

So this is the shift decision's rule applied to two more operators, and here it
is also the arithmetically correct answer rather than merely the convenient one.
Not a bug — do not "fix" it toward FPC in the default dialect.

**`--strict-fpc` does NOT yet cover these two** — still true, verified
2026-08-30. That gap mirrors the one
[[bug-a-strict-fpc-does-not-reproduce-fpc-shift-widths]] closed for shifts, and
is filed as **[[compat-pascal-the-strict-fpc-flag-family-is-incomplete]]**
(`backlog/`), which carries `Abs`/`Sqr` widths as its first row alongside
pointer difference and `TypeInfo` name. Until it lands, a port of FPC
bit-twiddling can pin shift width with the flag but not `Abs`/`Sqr`.

> Corrected 2026-08-30 (frankD): this cited the slug
> compat-pascal-strict-fpc-abs-and-sqr-widths (written plain, not in backticks,
> because a dead slug quoted like a live one is indistinguishable from one), and
> it exists nowhere in `devdocs/progress/`. The *claim* was right and
> the work *is* filed — only the pointer was dead, which is the worse half:
> following it finds nothing, and "no such ticket" reads as **unfiled**, so the
> next reader either drops it or files a duplicate.

## `High`/`Low` of a SHORTSTRING expression

`sh: string[10]`, `s: AnsiString`, measured against fpc 3.2.2:

| operand | fpc `-Mobjfpc` | fpc `-Mdelphi` | pxx |
| --- | --- | --- | --- |
| `'abc'` | 0 .. 2 | 0 .. 2 | same |
| `('ab')` | 0 .. 1 | 0 .. 1 | same |
| `sh` | 0 .. 10 | 0 .. 10 | same |
| `s` | 1 .. 3 | 1 .. 3 | same |
| `'ab' + s` | 1 .. 5 | 1 .. 5 | same |
| `s + 'x'` | 1 .. 4 | 1 .. 4 | same |
| **`sh + 'x'`** | **0 .. 255** | 0 .. 255 | **1 .. 3** |
| **`'ab' + 'cd'`** | **0 .. 255** | **1 .. 4** | 1 .. 4 |

Only the last two rows differ, and both are the same fact: in FPC a
concatenation whose operands are all short/frozen strings is itself a
SHORTSTRING expression, so its bounds are the DEFAULT CAPACITY — 0 .. 255 —
rather than anything to do with the value. pxx has no shortstring-expression
type: `SizeOf(sh)` is 8 here and 11 in FPC, so the whole capacity model differs,
and matching those two cells means changing the string model rather than the
intrinsic.

Two reasons the default stays ours:

- FPC is not self-consistent about it. `'ab' + 'cd'` is 0 .. 255 in objfpc mode
  and 1 .. 4 in Delphi mode — and 1 .. 4 is pxx's answer, so pxx already agrees
  with one of FPC's own two answers.
- 0 .. 255 is not a usable bound for the value: `for i := Low(sh + 'x') to
  High(sh + 'x')` walks 254 characters that are not there. No correct program
  depends on it.

Recorded while closing the `High`/`Low` operand row of
`bug-p-every-compile-time-intrinsic-hand-rolls-its-own-operand-parser`;
`test/test_high_low_operand_shapes.pas` pins every row that DOES agree and says
in its header which two do not.

## A generic's own type-parameter name, reused as a member/param/local name

**pxx accepts; FPC rejects.** Recorded 2026-08-27 while fixing
[[bug-p-two-generic-templates-cannot-share-a-nested-type-name]] (`done/`).

> Corrected 2026-08-30 (frankD): this cited
> `bug-p-a-nested-type-may-name-a-field-after-an-enclosing-type-parameter`, a
> descriptive slug that has never existed. Third dead ticket pointer in this
> file; the other two were absorbed into surviving tickets, this one was simply
> never the name.

Inside `generic TG<T> = class ... end`, the type parameter `T` is in the class's
scope, so FPC 3.2.2 treats a field, parameter, local or method also named `T` as
a redeclaration:

| shape | FPC 3.2.2 | pxx |
| --- | --- | --- |
| `generic TG<T> = class private t: T; ... end` | `Duplicate identifier "T"` | compiles |
| `procedure TG.S(const t: T)` | `Duplicate identifier "T"` | compiles |
| `procedure TG.S(...); var t: T;` | `Duplicate identifier "T"` | compiles |
| `generic TG<T> = class procedure T(...); end` | `overloaded identifier "T" isn't a function` | compiles |
| **`public type TRec = record t: T; end`** | **accepted** | **accepted** (this one was the bug) |

The last row is the one that matters and is NOT a divergence: a nested type is
its own scope, so `record t: T` is legal in both, and it is
`TDictionary<K,V>.TPair`'s exact shape. pxx used to reject it, which is what the
fix addressed.

The first four rows fall out of that fix rather than being chosen: the
substitution pass now recognises name positions, so it stops corrupting them,
and there is no scope model at that layer to tell "nested type's scope" from
"the class's own scope" and refuse only the latter. That is the
**not-a-defect** direction of the compat table in CLAUDE.md — we accept a form
FPC rejects — and the alternative was not "reject like FPC" but the previous
behaviour, which SILENTLY MISCOMPILED all five rows.

No correct FPC program can observe the difference: every program in rows 1-4 is
one FPC refuses to build, so nothing portable depends on pxx refusing it too.
Worth a diagnostic some day if a scope model appears at that layer; not worth
inventing one for this.

## `SysUtils.Error(TRuntimeError)` raises where FPC halts

*Recorded 2026-08-28, with
[[feature-sysutils-delphi-exception-api-gaps-found-by-rtl-generics]].*

FPC's `Error(reRangeError)` produces an **uncatchable** runtime error 201 and
terminates. Ours raises a catchable exception mapped to the nearest SysUtils
class (`ERangeError` here), so a surrounding `try..except` sees it.

**Deliberate, on two grounds.** It is inside the "error handling stays ours"
ruling — a strict flag governs how source is compiled, not how a program dies.
And it matches our own runtime, which is the consistency that matters more than
parity here: pxx already surfaces a division by zero as a catchable
`EDivByZero` and a malformed `StrToInt` as `EConvertError`, so a halting
`Error` would be the odd one out in its own RTL.

**The cost, stated so it is not rediscovered as a surprise:** a catchable
`Error` can be swallowed. Every call site that motivated this — 7 in
`generics.defaults.pas` — is the `else` arm of a `case` over a type kind, i.e.
"this cannot happen"; if one ever does happen inside a `try..except`, FPC would
stop the program and we would continue. If that bites, the fix is to halt, and
this entry is the record that the choice was made knowingly rather than by
default.

**The symptom to look for**, since an entry you must already suspect to go read
is not findable: *if a vendored consumer appears to CONTINUE PAST AN IMPOSSIBLE
STATE — an `else` arm that says "cannot happen" is reached and the program keeps
running, or a `try..except` reports an error it has no business seeing — suspect
a swallowed `Error`.* Under FPC the program would have stopped there. Grep the
consumer for `Error(re` and check whether any caller wraps it in a handler.

Verified against FPC 3.2.2: `test/lib_sysutils_delphi_exceptions.pas` runs
identically under both for its first 18 rows and diverges at exactly this point.

## `VarType` of an integer LITERAL is `varInteger`, where FPC says `varShortInt`

`lib/rtl/variants.pas` now speaks FPC's public `varXxx` numbering (the internal
`VT_*` tags stay private — the same facade seam as `decide-rtti-kind-numbering`).
Measured against fpc 3.2.2, **11 of the 12 rows agree exactly**. One does not:

```pascal
var v: Variant; i: Integer;
v := 1;         { pxx: varInteger (3)   FPC: varShortInt (16) }
i := 1; v := i; { pxx: varInteger (3)   FPC: varInteger  (3)  — agree }
```

**FPC narrows an integer LITERAL to the smallest type that holds it**, so the
variant's reported type depends on the literal's magnitude: `v := 1` is
`varShortInt`, and a larger literal would report something else again. pxx has
one integer tag and does not narrow, so it reports `varInteger` throughout.

**Deliberate, and the cheap side of the trade.** Matching FPC here means
narrowing integer literals at the assignment — a language change with
consequences far beyond `VarType`, to buy parity on a value that changes with
the *literal* rather than with the program's meaning. The line that real code
writes, `v := someInteger`, agrees with FPC exactly; it is the bare-literal form
that differs, and it differs in the direction of being more predictable.

**The symptom to look for:** *code that switches on `VarType` and has a separate
`varShortInt` / `varByte` / `varSmallint` arm will take its `varInteger` arm
instead under pxx.* That is only a bug if the arms disagree about more than
width. FPC-portable code that wants "is this an integer at all" should use
`VarIsNumeric`, or test against the set, not a single sized code.

**Not a divergence, despite looking like one:** a `Char` and a one-character
string both report `varString` (256). FPC has no char variant at all — `v := c`
with `c: Char` reports 256 there too — so this is parity. pxx reaches it by
folding its private `VT_CHAR` tag onto `varString` at the seam, which is also
what stopped `VarType(v) = varString` from being false for `'x'`.

Verified against FPC 3.2.2: `test/lib_variants_vartype_codes.pas` asserts every
row above, and marks the divergent one in place next to the row that agrees.

## `{ }` comments: nesting depends on the mode, and only `{$mode tp}` diverges

> Corrected 2026-09-28 (frankD). This section said "FPC ends a `{ }` comment at
> the first `}`" in every mode. Measured with FPC 3.2.2 and pin v447
> (fad87004e4e8) on `{ a record like {Code, Data} in a comment }` followed by a
> `begin WriteLn(1) end.`, per mode line:

| mode | FPC 3.2.2 | pxx v447 |
| --- | --- | --- |
| none (FPC's `fpc` mode) | nests, with `Warning: Comment level 2 found` | nests |
| `{$mode objfpc}` | nests, with the same warning | nests |
| `{$mode delphi}` | does not nest: `Fatal: Syntax error, "BEGIN" expected but "in" found` | does not nest: `error: unexpected character` |
| `{$mode tp}` | does not nest: the same syntax error | **nests** |

So the one divergence is `{$mode tp}`: pxx treats it as its default dialect
(`tp` is an inert marker, see docs/reference/modes.md), so it nests there and
FPC does not.

Direction there: **we accept a form FPC rejects**, which is the "not a defect"
row of CLAUDE.md's compat table, and it cannot silently miscompile valid FPC
source — any FPC program with this shape fails to compile under FPC's `tp`
mode, so no working program depends on the early close.

Recorded anyway because it was a live trap **for test authors**. It was met in
a `{$MODE DELPHI}` test; pxx v447 refuses that shape in delphi mode too, so the
trap that remains is `{$mode tp}`: a `.pas` in `test/` whose header comment contains a `}` compiles
under pxx and is rejected by FPC, so the FPC oracle silently disappears and the expectation ends up
unverified against anything. Met on 2026-08-28 writing
`test/test_class_method_to_method_pointer.pas`; the giveaway is FPC reporting a
syntax error at a line and column inside what looks like a comment.

**Use `tools/fpc_diff_probe.sh` rather than a hand-rolled FPC comparison — it
already refuses to score a case whose oracle died.** It prints

```
SKIP        <name>    no oracle: fpc cannot compile it, so this case proves nothing
```

and its summary adds `(a SKIP is not a pass -- fix the case or drop it)`. Someone
hit a dead oracle before and hardened the tool for it; the hardening is real and
it is the reason this trap is survivable. **What it cannot do is travel to a
comparison you write by hand**, which is exactly where it bit here — a shell
one-liner that runs `fpc` and diffs the output has no idea the compile failed,
and a silently empty oracle looks identical to an oracle that agreed. That
asymmetry is the whole argument for the probe: *an oracle that could not look and
an oracle that found nothing must never print the same.*

## A `resourcestring` is assignable in pxx; FPC refuses the direct store

*Landed 2026-08-28 with [[bug-p-a-resourcestring-is-not-addressable]].*

FPC treats a `resourcestring` as a runtime-replaceable variable — which is why
`@SFoo` is legal there and why Delphi's `Exception.CreateRes(@SArgumentOutOfRange)`
works — but it still refuses a direct store to the name:

```pascal
resourcestring SFoo = 'text';
var p: ^string;
...
SFoo := 'other';    { fpc: Variable identifier expected    pxx: accepted }
p := @SFoo; p^ := 'other';   { both: fine }
```

pxx gives a resourcestring ordinary initialised string storage, so the bare
assignment compiles. This is the **"we accept a form FPC rejects"** row of
CLAUDE.md's compat table: no program that compiles under FPC can observe it, so
it is a dialect fact rather than a defect, and it is recorded here instead of in
a ticket.

**The reason it is worth writing down anyway** is that the two halves are easy to
conflate when reading the code: the addressability (a real compatibility fix, 28
call sites in rtl-generics depended on it) and the assignability (a side effect
of how it was fixed, which FPC does not share). A future session tightening this
to match FPC would be spending effort on the second half, which buys no corpus
and no correctness — while a future session *relying* on the assignment would be
writing code FPC cannot compile.

**Do not use it in an FPC-oracled test.** The oracle dies on the assignment line
with *Variable identifier expected*, and per the trap above, a dead oracle and an
agreeing oracle look identical in a hand-rolled comparison. Write through the
pointer instead — both accept that.

---

## `{$Q+}` catches a 32-bit overflow that `fpc -O2` misses

The mirror image of every other entry here: this is a divergence where **we are
the stricter and more correct side**, so it is not a defect on either the
"FPC accepts a form we reject" row or the "we accept a form FPC rejects" row of
CLAUDE.md's compat table. It is written down because *seen and recorded nowhere*
is the worst state — the next person to hit it re-discovers it and files it as a
bug.

```pascal
{$Q+}
var n, k: LongInt;
...
n := 0;
try
  for k := 1 to 40 do n := n + 100000000;   { 4e9, past 2^31 }
except
  on E: Exception do ovf := True;
end;
{ pxx -O0/-O1/-O2/-O3:  ovf = TRUE   (overflow detected) }
{ fpc -Mobjfpc -O2:     ovf = FALSE  (silently wraps)    }
```

FPC evaluates the addition at 64-bit register width and the overflow happens
where the 64-bit value narrows into the 4-byte slot, which its `{$Q+}` check
does not cover. pxx range-checks the value against the destination width before
storing (`EmitOvfCheckNarrowX64`, added for
`bug-a-qplus-misses-32bit-overflow` — we had exactly FPC's gap and closed it).

**Not a compat ticket, and specifically not one to "fix".** `{$Q+}` asks for
overflow checking and we deliver it; matching FPC here would mean deliberately
re-introducing the bug that ticket closed.

**Do not use `{$Q+}` overflow on a 32-bit type in an FPC-oracled differential
test** — the oracle disagrees by design, and a differential harness reports that
as a failure of ours.

Found 2026-08-28 while writing `w2stress.pas` for the `-O3` W2 pass
(`c93292fe4`). It **predates that work and is unrelated to it**: the pre-W2
baseline compiler produces the identical `ovf = TRUE`, at all four `-O` levels.

## A narrowed `GetHashCode: Integer; override` is accepted; FPC requires `PtrInt`

*Found 2026-08-28 by frankB while driving rung 3; verified independently here.*

```pascal
type TFoo = class
  function GetHashCode: Integer; override;   { fpc: rejected   pxx: accepted }
end;
```

FPC: *There is no method in an ancestor class to be overridden:
"GetHashCode:LongInt;"* — the ancestor returns `PtrInt`, and FPC matches the
override on the full signature. pxx accepts the narrowed return type.

**Not a defect**, by CLAUDE.md's *"we accept a form FPC rejects"* row: no program
that compiles under FPC can observe it. And it is not the silent-wrong-behaviour
escape either — checked rather than assumed, which is the part worth copying. A
narrow override returning `-7` reads back as `-7` through a `TObject` variable,
so the value is **sign-extended, not truncated**. A wrong value here would have
made it a bug in Track P's lane at its own prio instead of a line in this file.

`GetHashCode: PtrInt; override` — the parity form — compiles on both and gives
identical results, as does the `Equals` form, under `{$mode objfpc}` and
`{$mode delphi}` alike.

**The `{$mode}` line is load-bearing in any probe of this.** With no `$mode` at
all, FPC rejects the program for an unrelated reason (`class` is unavailable in
the default mode), and that rejection looks exactly like FPC refusing the
override. It cost one wrong conclusion here on 2026-08-28: the failure was read
as evidence about the construct when it was evidence about the scaffolding.
Confirm the failure is the one you are hunting before recording a limit from it.

## `p - q` counts ELEMENTS, always; FPC counts bytes when either side is untyped

Per [[decide-pointer-difference-unit]], decided 2026-08-25. FPC scales by the
element size only when **both** operands are typed pointers; when either side is
an untyped `Pointer` there is no stride to divide by, so it answers **bytes**.
Under FPC's default `{$TYPEDADDRESS OFF}` that includes `@x`. pxx scales by the
**left** operand's stride whatever the right operand is.

```pascal
var a: array[0..7] of Integer; p, p0: ^Integer; u: Pointer;
p0 := @a[0]; p := @a[2]; u := @a[0];
{ p - p0    : fpc 2        pxx 2  }
{ p - u     : fpc SizeOf   pxx 2  }
{ p - @a[0] : fpc SizeOf   pxx 2  }
```

**The FPC column is a byte count, so it is not one number — and a `{$mode}` line
decides which.** `Integer` is 16-bit in FPC's default mode and 32-bit under
`-Mobjfpc` / `-Mdelphi`, so this exact program prints **4** under plain `fpc` and
**8** under `fpc -Mobjfpc`, while pxx prints 2 in both. Measured on v393, both
modes. Anyone writing "fpc 8" from memory has silently assumed objfpc; the
divergence is bytes-vs-elements, never a particular integer.

Direction: **we give a different answer to a program FPC also accepts**, so it is
a real divergence and not the "we accept a form FPC rejects" row. It is chosen:
the uniform rule is derivable from the language — *a pointer difference counts
elements* — whereas FPC's is derivable only from `{$TYPEDADDRESS OFF}`, i.e. from
a switch rather than from the type.

**Porting advice** (this is what the rejected diagnostic would have printed, and
both spellings were checked against FPC as well as pxx — they agree on both):

- want elements → cast the untyped operand to the pointer type: `p - PInt(u)`
  gives **2** on both;
- want a byte count → go through `PtrUInt`: `PtrUInt(p) - PtrUInt(u)` gives
  **8** on both (objfpc mode).

**`--strict-fpc` does NOT restore the byte semantics today.** The decision routed
it there, but it is unimplemented: measured on v393, `--strict-fpc` and
`--mimic-fpc` both still print 2. The follow-up was folded into
[[compat-pascal-the-strict-fpc-flag-family-is-incomplete]] at prio 15 — cite that,
not `compat-pascal-strict-fpc-pointer-difference-bytes`, which was absorbed and
no longer exists as a ticket.

## `Null` and `Unassigned` share one tag, and neither raises

Per [[decide-should-a-null-variant-raise-like-fpc]], decided 2026-08-25. pxx
spells FPC's `Null`, FPC's `Unassigned` and NilPy's `None` with a single
`VT_EMPTY` tag. FPC keeps them apart, prints an `Unassigned` as empty, and
**raises** for a `Null`.

Measured on v393 against `fpc -Mobjfpc`:

| | pxx | FPC |
| --- | --- | --- |
| `VarType(Null)` | `0` (varEmpty) | `1` (varNull) |
| `VarType(Unassigned)` | `0` | `0` (varEmpty) |
| `VarIsNull` / `VarIsEmpty` of `Null` | True / **True** | True / False |
| `VarIsNull` / `VarIsEmpty` of `Unassigned` | **True** / True | False / True |
| `WriteLn(v)` and `string(v)` of `Unassigned` | `[]` | `[]` |
| `WriteLn(v)` and `string(v)` of `Null` | `[]`, exit 0 | **`EVariantTypeCastError`**, exit 217 |

FPC's message is *Could not convert variant of type (Null) into type (String)*,
and it dies at the `WriteLn` before the cast is reached.

So the consequence a reader actually hits is that **both predicates answer True
for both spellings** — a program branching on `VarIsNull` to tell a SQL NULL from
an uninitialised variant cannot do it here.

Direction: a real divergence, chosen. The conflation buys one propagating empty
tag across three frontends' spellings of the same idea.

**Arithmetic is the case where one tag is not a compromise but the right answer**
— checked rather than assumed. FPC propagates *both* through arithmetic as
themselves and raises for neither: `Null + 1` is `Null`, `Unassigned + 1` is
`Unassigned`. pxx propagates its single tag. The observable behaviour therefore
agrees — the value keeps propagating, nothing raises — and only the tag `VarType`
reports differs. That is what `builtin.pas`' `PXXVarBinOpPas` is relying on, and
until now it was recorded only there and in `lib/rtl/variants.pas`' header.

## `SetLength` on a `string[N]` clamps at N; FPC clamps only at 255

Decided 2026-09-29 (frankuser, with [[bug-a-setlength-on-a-shortstring-does-not-clamp-at-its-capacity]]).
Measured against fpc 3.2.2:

| | pxx | FPC |
| --- | --- | --- |
| `SetLength(s, 1000)`, `s: ShortString` | 255 | 255 |
| `SetLength(t, 50)`, `t: string[10]` | **10** | 50, and a fill over `Length(t)` overruns `t` |
| the same on a `string[8]` record field, a `string[6]` array element, a `p^` of a `^string[8]` | **8 / 6 / 8** | 50 / 50 / 50 |
| `SetLength(s, -1)`, `SetLength(s, n)` with `n = -5` | 0, 0 | 255, 251 (the count's low byte, measured) |
| `HexStr(1, 300)` into a ShortString | 255 characters | 44 (FPC takes the width constant as a byte and warns) |

FPC's `string[10]` result is an overrun, not a value, since the length prefix
claims bytes the variable doesn't have. pxx clamps at the declared capacity so
that a loop over `Length` stays inside the buffer. Where FPC is well-defined,
a ShortString at 255, pxx matches it
(test_setlength_on_a_shortstring_clamps_at_255, FPC's own output); the
string[N] rows are pxx's own expected output
(test_setlength_on_a_string_n_clamps_at_n).

Direction: a real divergence, chosen for memory safety. It applies in the
default build and under `-uPXX_MANAGED_STRING`, where every `string` is frozen.

## `x.Free` sets the variable to `nil`; FPC leaves it dangling

**Decided by the owner, 2026-12-10: keep it.** pxx desugars `obj.Free` to
`if obj <> nil then begin obj.Destroy; FreeMem(obj); obj := nil end`
(`compiler/pasparser_stmt.inc`, GenMakeFreeObject; the field form is beside
it). FPC's `TObject.Free` cannot clear the caller's variable, so FPC leaves it
pointing at the freed object, and offers `FreeAndNil` to clear it.

Only the variable that `Free` was called through is cleared. Copies still
dangle, in both compilers. A program that tests `Assigned(x)` after `x.Free`
gets `FALSE` from pxx and `TRUE` from FPC 3.2.2. A programmer who expects
FPC's behaviour there will be surprised, so the difference is listed in
`docs/getting-started/from-fpc.md`.

`--strict-fpc` does not cover it. Whether it should is an open question:
[[compat-pascal-consider-strict-fpc-free-keeps-the-variable]].

