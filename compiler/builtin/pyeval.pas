{ pyeval — a real exec()/eval() for the Python subset uforth's PYTHON-bodied
  words are written in (feature-lib-pyexec, engine 1: the reflective
  tree-walker). Correctness reference; a JIT drops in later over the same
  grammar.

  MILESTONE 1 (this unit's initial scope): the 60 "pure-stack" corpus blocks —
  the ones that touch only push/pop/fpush/fpop and NO other vm.* member. That is
  exactly the set of PYTHON-bodied stdlib words (SWAP, OVER, ROT, /, MOD, bit
  ops, ternary min/max, …) that SEGFAULT today because pyexec is a stub.

  Grammar: statements separated by `;`/newline, plus COMPOUND blocks with Python
  indentation — if/elif/else, while (+break), for-in over range()/lists.
  Assignment + augassign, expression statements. Full expression grammar:
  ternary, boolean and/or/not, comparisons (incl. chains), |^& bit ops, <<>>
  shifts, +-*/ // %, unary -/+/~, calls, int/float/hex literals, names,
  True/False/None. Locals live in pyeval's own name/value arrays (LclSet) —
  TPyDict keyed by an AnsiString-boxed Variant is unreliable (see LclSet note).

  Still out of scope (M2/M3, or the bignum tail): attribute access (vm.here),
  subscripts (vm.memory[i]), method calls (vm.define_word), def, arbitrary-
  precision ints (`x & 0xFFFFFFFFFFFFFFFF` as unsigned), f-strings. Rejected with
  a clear error rather than misbehaving.

  Host bridge (M1 convention): a bare call `push(x)` / `pop()` / `fpush(x)` /
  `fpop()` dispatches through PyHostCall(g["vm"], name, args) — the trampoline
  reflects the method on vm's class (case-insensitively) and calls its code
  pointer through a typed proc-pointer cast whose shape matches (RetKind, Arity,
  float-ness). pxx's own codegen supplies each target's ABI; no hand asm. See
  test/test_pyeval_m1.pas for the standalone driver.

  IMPLEMENTATION NOTE — every node evaluator is a PROCEDURE returning through a
  `var res: Variant`, never a Variant-returning function. A Variant function whose
  Result is assigned from another Variant call corrupts the value under the
  current codegen (NRVO/hidden-dest aliasing — see
  project_variant_fn_return_forward_nrvo_corruption / a filed Track A ticket).
  var-out procedures sidestep it entirely. Helpers that BUILD a variant via
  pointer writes (Make*, pyadd_v, …) are safe as functions.

  NOT auto-used by NilPy yet: build + test standalone first so a parse error here
  cannot break every NilPy compile. Wiring exec()->EvalPyStmts is the last step
  of the arc (feature-lib-pyexec build plan step 5). }
unit pyeval;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
interface

uses pylib, typinfo, promocore;

{ Run a statement sequence `src` with globals g / locals l (Python's explicit
  exec form; uforth always passes both). Assignments write locals; name reads
  try locals then globals. }
procedure EvalPyStmts(const src: AnsiString; g: TPyDict; l: TPyDict);
{ eval(src) — evaluate ONE expression against the same namespaces and yield its
  value. The var-out procedure is the real one (see the IMPLEMENTATION NOTE
  above); the function is the shape a call site can use as an expression, and
  it only ever writes its Result THROUGH the var parameter, never assigns it
  from another Variant call, which is the form that corrupts. }
procedure EvalPyExpr(const src: AnsiString; g: TPyDict; l: TPyDict;
                     var res: Variant);
function pyeval_expr(const src: AnsiString; g: TPyDict; l: TPyDict): Variant;

{ Reflect `name` on vm's class and call it with the variant args held in the
  TPyList `args` (args.at(0..count-1)); the boxed result comes back in `res`.
  Args ride in a TPyList rather than an `array of Variant`: an OPEN array of
  Variant silently miscompiles (indexing/Length reads only the first element —
  Track A ticket), and a class value is just a pointer that lowers cleanly.
  Public so the eventual bound-method path (M3) and tests can share it. }
procedure PyHostCall(vmobj: Pointer; const name: AnsiString;
                     args: TPyList; kwNames: TPyList; var res: Variant);

{ Reverse bridge: invoke a captured pyeval closure (a nested `def` passed to a
  host method as a value) with one Variant argument. NilPy's PyMakeDynCall routes
  here when the callee variant carries the VT_PYCLOSURE tag. }
function PyClosureCall1(const clv: Variant; const a0: Variant): Variant;

{ Pointer-form reverse bridge: a closure stored in a Callable/Pointer field
  (Word.native) and called as `word.native(vm2)`. pyclosure_is tells a closure
  object apart from a real compiled function address so the field-call site can
  branch. }
{ Box a class's RTTI blob address as a VT_CLASSREF variant — how a NilPy CLASS
  used as a VALUE is represented (`cls = A`, `{"a": A}[k](x)`). The AN_CLASSREF
  lowering calls this BY NAME, so it must stay in the interface. }
function PyBoxClassRef(p: Pointer): Variant;
function pyclassref_is(const cb: Variant): Boolean;

function pyclosure_is(p: Pointer): Boolean;
function pyclosure_call_ptr(objptr: Pointer; const a0: Variant): Integer;
{ The same call, keeping the RESULT — what a key function is for. }
function pyclosure_call1(objptr: Pointer; const a0: Variant): Variant;
{ Python's `sorted(xs, key=..., reverse=...)`. Lives here rather than in pylib
  because the key is a CLOSURE and only this unit can invoke one. Stable
  merge order (PySortOrder, shared with list.sort): stability is part of
  sorted()'s contract — equal keys keep their input order.
  key = nil means sort by the elements themselves. }
function sorted(l: TPyList; key: Pointer = nil; reverse: Boolean = False): TPyList;
{ sorted(d, key=..., reverse=...) over a DICT — Python sorts its KEYS. The
  no-key form already reached a list somehow, but `sorted(d, key=f)` had no
  overload to bind to and failed with 'no overload of sorted matches these
  arguments' (bug-nilpy-sorted-over-a-dict-with-a-key-function). Delegates to
  the list form over keylist, so the key/reverse handling stays in one place. }
function sorted(d: TPyDict; key: Pointer = nil; reverse: Boolean = False): TPyList; overload;
{ a str is an iterable too: sorted("cba") -> ['a','b','c'] }
function sorted(const s: AnsiString; key: Pointer = nil; reverse: Boolean = False): TPyList; overload;
{ sorted(<variant>) — a VARIANT argument, which is what a list element, a dict
  value or an unannotated parameter is. Without it the call bound the TPyList
  overload and the compiler inserted an unchecked unwrap, so a variant holding a
  STRING was reinterpreted as a list instance and `for x in ["cab"]: sorted(x)`
  SEGFAULTED. `list` never had the bug because it has such an overload; this is
  the same fix on the pyeval side.
  bug-nilpy-a-variant-argument-binds-a-class-overload-and-is-unwrapped-unchecked }
function sorted(const v: Variant; key: Pointer = nil; reverse: Boolean = False): TPyList; overload;

{ min(l)/max(l) over a LIST, WITH Python's `key=`. They live here rather than in
  pylib beside the scalar min/max because `key=` needs PyCallKey1's callable
  dispatch, and `pyeval uses pylib`, not the reverse — the same constraint
  sorted() is here for. The keyless list form moved here whole rather than
  staying in pylib as a sibling, which would have made `min(xs)` ambiguous
  across the two units.

  `min(xs, key=f)` only RESOLVES because the keyword promoter now falls back
  across units (bug-nilpy-keyword-arg-vs-overload-set): `min` is picked from
  pylib's two-Variant scalar form, and the keyword `key` is what re-targets it
  here.

  Python compares the KEYS and returns the ELEMENT, and on a tie returns the
  FIRST — so the scan keeps a strict > / < and never replaces on equality. }
function min(l: TPyList; key: Pointer = nil): Variant; overload;
function max(l: TPyList; key: Pointer = nil): Variant; overload;
{ ...and over a DICT or a STR, which sorted() has carried since
  bug-nilpy-sorted-over-a-string-segfaults and min/max never grew. Without them
  the dict/str HANDLE bound to the TPyList overload above and was walked as a
  list — `max(d, key=len)` answered "expected a number, got object" and
  `max(s, key=f)` answered a bogus '>' TypeError. Latent until 7b73a385d moved
  the callable->Pointer coercion into PyBindKwArgs, which made the `key:
  Pointer` candidates VIABLE for a keyword call and so newly reachable for
  receivers they cannot walk; before that these calls fell through to the
  variant arm, which normalises through pylist_v.
  regression-test-nilpy-test-nilpy-max-min-iterables }
function min(d: TPyDict; key: Pointer = nil): Variant; overload;
function max(d: TPyDict; key: Pointer = nil): Variant; overload;
function min(const s: AnsiString; key: Pointer = nil): Variant; overload;
function max(const s: AnsiString; key: Pointer = nil): Variant; overload;
{ ...and over a VARIANT receiver, which is what a function PARAMETER holding a
  list is. Without this arm the variant bound a CLASS-typed keyed overload
  (TPyList) and was walked as a list: `min(xs, key=pk)` inside a def answered
  "expected a number, got object" while the identical call at module level, where
  xs has a static list type, worked.
  regression-test-nilpy-test-nilpy-min-max-key-in-a-variable }
function min(const v: Variant; key: Pointer = nil): Variant; overload;
function max(const v: Variant; key: Pointer = nil): Variant; overload;
{ ...and over a CURSOR: drain, then the routine that already exists. Declared
  AFTER the others on purpose — declaration order decides which class overload
  a VARIANT argument unwraps into, and putting these first made sum(v)/min(v)
  over a variant holding a list bind the cursor parameter and segfault. }
function sorted(it: TPyIter; key: Pointer = nil; reverse: Boolean = False): TPyList; overload;
function min(it: TPyIter; key: Pointer = nil): Variant; overload;
function max(it: TPyIter; key: Pointer = nil): Variant; overload;
{ ...and over a RANGE, which is a sequence rather than a cursor but reaches
  these the same way: materialise once, then the routine that already exists. }
function sorted(r: TPyRange; key: Pointer = nil; reverse: Boolean = False): TPyList; overload;
function min(f: TPyFile; key: Pointer = nil): Variant; overload;
function max(f: TPyFile; key: Pointer = nil): Variant; overload;
function min(q: TPyDeque; key: Pointer = nil): Variant; overload;
function max(q: TPyDeque; key: Pointer = nil): Variant; overload;
function min(r: TPyRange; key: Pointer = nil): Variant; overload;
function max(r: TPyRange; key: Pointer = nil): Variant; overload;

{ `map(f, xs)` / `filter(f, xs)` over an arbitrary callable VALUE -- the
  general form beside the existing map(int|str|float, xs) conversion shims.
  Same PyCallKey1 dispatch sorted()'s key= already uses. }
function pymap_call(key: Pointer; l: TPyList): TPyList;
function pyfilter_call(key: Pointer; l: TPyList): TPyList;

{ The LAZY forms — CPython's `map` and `filter` are cursor objects, not lists
  (feature-nilpy-lazy-iterator-objects). The cursor itself lives in pylib; these
  two exist here only because a map cursor has to CALL the callable it stored
  and PyCallKey1 lives in this unit. Installing PyIterCallHook at construction
  is what guarantees the hook is set before any cursor can reach it — there is
  no unit-initialisation order to depend on. }
function pymap_iter(key: Pointer; const v: Variant): TPyIter;
function pyfilter_iter(key: Pointer; const v: Variant): TPyIter;
{ ONE entry each, taking a cursor — the frontend converts the iterable once
  (PyMakeIterOf). There was briefly a spelling per argument type here, because
  the parser arm reaches these through FindProc and it never consults overloads
  ([[project_findproc_by_name_ignores_overloads]]); `range` arriving as a
  fourth iterable shape is what showed that dispatch to be the wrong mechanism
  rather than merely a verbose one. }
function pymap_iter_i(key: Pointer; up: TPyIter): TPyIter;
{ `map(f, a, b, ...)`: see pylib's pyiter_map_star. }
function pymap_star_iter(const cb: Variant; items: TPyList): TPyIter;
function pyfilter_iter_i(key: Pointer; up: TPyIter): TPyIter;

{ Build a closure from raw SOURCE text — the compiled frontend's lowering of a
  Python `lambda`: `lambda vm: vm.push(A)` becomes
  pyclosure_src_new('vm', 'return vm.push(A)') with each free name's VALUE
  captured at build time via pyclosure_src_cap (returns the object, so the
  frontend can chain caps as one expression). The result is the same
  magic-sentinel closure object Word.native already dispatches on. }
function pyclosure_src_new(const params, srcText: AnsiString): Pointer;
function pyclosure_src_cap(obj: Pointer; const name: AnsiString; const v: Variant): Pointer;
function pyclosure_setarity(obj: Pointer; req, tot: Int64): Pointer;

{ BOUND COMPILED FUNCTION: a nested def taken as a value whose captures must
  travel with it (uforth's MARKER: `def restore(v): ...snapshot locals...;
  define_word(name, native=restore)`). The object carries the COMPILED code
  address plus each captured value as a register word; the field-call bridge
  recognises it by magic (like a closure) and calls code(arg, bound...).
  The body runs NATIVELY — no pyeval subset limits. }
function pyboundfn_new(code: Pointer; n: Int64; a0var: Int64): Pointer;
function pyboundfn_bind(obj: Pointer; idx: Int64; v: Int64): Pointer;
{ Bind a FLOAT capture by its BIT PATTERN. Handed to pyboundfn_bind, a Double
  met an Int64 parameter and was CONVERTED (1.0 -> 1), and the body's Double
  parameter then read the integer's bits: 0.0 on i386 and arm32, 4.6e18 on the
  ESP. The bridge passes the word through untouched, so storing the bits is what
  makes the callee read the value. }
function pyboundfn_bind_dbl(obj: Pointer; idx: Int64; v: Double): Pointer;
{ Declare how many OWN parameters the compiled body takes before its captures.
  Without it the bridge assumes one — see the NOwn note on TBoundFnObj. }
function pyboundfn_setown(obj: Pointer; nown: Int64): Pointer;
{ Declare that own parameter `si` is the lambda's `*args` slot: the bridge then
  PACKS the caller's surplus arguments into the TPyList the body declares
  there, and drops the fixed-arity check for an open-ended one. }
function pyboundfn_setstar(obj: Pointer; si: Int64): Pointer;
{ Declare which bound slots are a lambda's DEFAULTED parameters, so a caller
  that supplies one overrides the default instead of having the argument
  silently dropped — see the NDef note on TBoundFnObj. }
function pyboundfn_setdefaults(obj: Pointer; base, count, varmask: Int64): Pointer;
{ Hand the carrier the callee's SIGNATURE record -- the same static .data record
  a tag-8 pair carries, so a keyword argument through a lifted lambda or nested
  def matches a parameter NAME instead of meeting a refusal. It supplies the
  NAMES only: the default VALUES stay in the bound slots, because a lambda's
  defaults are captured per INSTANCE while the record is one static array per
  proc. refactor-a-one-signature-record-for-every-callable-carrier }
function pyboundfn_setsig(obj: Pointer; sig: Pointer): Pointer;
{ Bind a CLASS capture, taking a reference so it outlives the enclosing call. }
function pyboundfn_bind_obj(obj: Pointer; idx: Int64; p: Pointer): Pointer;
function pyboundfn_is(p: Pointer): Boolean;
{ Is this pointer a heap CALLABLE — a pyeval closure or a lifted bound-fn —
  rather than a bare code address? The call-through-a-Callable-parameter path
  needs the question before it jumps: a lambda's value is an OBJECT, and the
  typed indirect call jumped into the object's own bytes
  (bug-nilpy-callable-annotated-param-segfaults-on-a-heap-callable). }
function pycallable_obj_is(p: Pointer): Boolean;
function pyboundfn_bind_var(obj: Pointer; idx: Int64; const v: Variant): Pointer;
{ Bind a `nonlocal` capture: an 8-byte heap CELL seeded with the current value,
  whose ADDRESS is what travels. The callee's parameter for such a capture is
  declared BY-REF (PyBodyDeclaresNonlocal -> Params[].IsRef), so the body stores
  THROUGH the bound word — and every other binder passes a value, so the body
  wrote through `0` and the process died
  (bug-nilpy-nonlocal-capture-in-an-escaping-closure-fails-to-parse). The cell
  outliving the enclosing frame is the point: it is what lets two calls to one
  escaped closure share state, the way CPython's cell does. Leaked with the
  bound-fn object, like pyboundfn_bind_var's slot — same reasoning, same rarity. }
function pyboundfn_bind_cell(obj: Pointer; idx: Int64; v: Int64): Pointer;
{ Bind a STR capture. The body's parameter is an AnsiString, one register word,
  but the enclosing local dies with its frame -- so the closure keeps its own
  reference in a private variant slot (BK_STRSLOT) and the bridge passes the
  string word read out of it. bug-n-a-returned-nested-def-reads-zero-for-its-
  captures-past-arity-three }
function pyboundfn_bind_str(obj: Pointer; idx: Int64; const s: AnsiString): Pointer;
{ A FRAME cell: the one shared storage for an enclosing local that some nested
  def declares `nonlocal`. CPython gives every closure over a frame — and the
  frame itself — ONE cell; pxx used to give each closure a fresh copy, so the
  frame did not see the closure's writes and vice versa
  (bug-nilpy-an-escaped-nonlocal-cell-is-not-shared-with-the-enclosing-frame).
  Allocated once in the enclosing prologue; every access on both sides is an
  indirection through it, and binding it into a closure passes the ADDRESS, so
  the storage survives the frame. Leaked like the bound-fn object it feeds:
  nothing owns the cell once both the frame and the closures are gone, and the
  shapes that reach here are few. SIXTEEN bytes whatever the value's width, as
  the body says: a variant cell needs a whole {tag, payload} slot, and the
  store may be a 32-bit `mov %eax,(%rcx)` for an inferred int or a full word for
  an Int64/Double. Over-allocating is free while under-allocating would
  scribble the next heap object. }
function pycell_new: Pointer;
{ The same cell as a REFCOUNTED block, for a frame's `nonlocal` local: the
  frame holds one reference through a hidden class local (released at scope
  exit like any other) and every closure bound over it holds one more
  (pyboundfn_bind_obj), so the cell dies with the last of them instead of
  never. The payload stays at offset 0, so every read and write through the
  pointer is unchanged; a marker after it lets the RAW2 finalizer recognise
  the block, and `isvar` says whether the payload is a variant to release.
  bug-nilpy-shared-nonlocal-frame-cell-is-never-freed }
function pycell_new_owned(isvar: Int64): Pointer;
{ Release a pycell_new cell held in the word at pp, and clear the word: a
  NilPy generator's variant ARGUMENT cell, freed when the generator is done or
  closed (SLReleaseLocalsAtDone). nil-safe, so a close after done is a no-op. }
procedure pycell_free_at(pp: Pointer);
function pyboundfn_call_ptr(objptr: Pointer; const a0: Variant): Integer;
{ Same call, but the callee's Variant RESULT is handed back. pyvar_callv* used
  the discarding form, so a lifted def reached through a VALUE always answered
  None — `return inner` then `f(1)`
  (bug-nilpy-returning-a-nested-def-yields-none). Var-out rather than a Variant
  function result: that return convention corrupts through this bridge. }
procedure pyboundfn_callv(objptr: Pointer; const a0: Variant; var res: Variant);
{ The general form: up to three OWN arguments before the bound captures. The
  one-argument wrapper above is the historic entry point. }
procedure pyboundfn_callvn(objptr: Pointer; const a0, a1, a2: Variant;
                           nargs: Int64; var res: Variant);
{ …and the form that knows a caller-side position may be a HOLE. A keyword
  argument can fill position 2 while leaving position 1 unsupplied, and an
  unsupplied position must keep its DEFAULT rather than read the pynone sitting
  in the slot. Bit k of suppliedMask set = caller position k was written.
  pyboundfn_callvn is this with every bit set. }
procedure pyboundfn_callvn_mask(objptr: Pointer; const a0, a1, a2: Variant;
                                nargs, suppliedMask: Int64; var res: Variant);

{ Invoke whatever kind of Python callable a value holds, with one argument or
  none. NilPy has four shapes — a BOUND METHOD (tag 8, {code, receiver}), a
  pyeval CLOSURE, a lifted bound-fn (both magic-tagged heap objects boxed as an
  integer), and a plain compiled def (its code ADDRESS, likewise boxed) — and
  every library that accepts a callable meets all four. The dispatch lived
  inside lib/pcl/tkinter.pas; it belongs here, next to the two object kinds only
  this unit can recognise. }
procedure pycall_value(const cb: Variant; const arg: Variant; withArg: Boolean);

{ The same dispatch, as an EXPRESSION — `f = <anything callable>` then `f(a, b)`.
  pycall_value answers "run this handler"; these answer "what does calling it
  give me", which is what a NilPy dynamic call site needs. All four shapes are
  covered, so the compiler no longer has to guess from the variant's tag which
  bridge to emit: PyMakeDynCall lowers `<variant>(args)` straight to these for
  arities 0..3. A nil payload raises TypeError, as Python does.

  Lives here, not in pylib, because two of the four shapes are objects only this
  unit can recognise — and pyeval is always loaded for a .npy program. }
function pyraise_class(const v: Variant): Variant;
function pyvar_callv0(const cb: Variant): Variant;
function pyvar_callv1(const cb: Variant; const a0: Variant): Variant;
function pyvar_callv_kw(const cb: Variant; nPos: Integer;
                       const a0, a1, a2, a3: Variant;
                       kwNames, kwVals: TPyList): Variant;
function pyvar_callv_kw_star(const cb: Variant; args, kwNames, kwVals: TPyList): Variant;
function pyvar_callv_kw8(const cb: Variant; nPos: Integer;
                        const a0, a1, a2, a3, a4, a5, a6, a7: Variant;
                        kwNames, kwVals: TPyList): Variant;
function pyvar_callv2(const cb: Variant; const a0, a1: Variant): Variant;
{ The four-argument dispatcher. Past arity 3 the old lowering calls through the
  callee's payload as a code ADDRESS — a segfault for a lambda, whose value is
  an object. bug-nilpy-a-four-parameter-lambda-segfaults-when-called }
function pyvar_callv4(const cb: Variant; const a0, a1, a2, a3: Variant): Variant;
function pyvar_callv3(const cb: Variant; const a0, a1, a2: Variant): Variant;
{ FIVE to EIGHT arguments through a callable VALUE. `fn(*xs)` where fn is a name
  bound to a def and xs holds five elements was refused outright -- the dispatch
  ladder stopped at four, and the arity guard in front of it said so at run time:
  `forwarded call got 5 arguments, expected 0 to 4`. Found by attempting
  lekkerzeilen, `lines.py:782`:

    from .geometry import _quad            { a DOTTED from-import binds a VALUE }
    _quad(out, *(quad if side > 0.0 else tuple(reversed(quad))))

  one written argument and a four-tuple, into `_quad(out, a, b, c, d)`. Four call
  sites in that one module, and CPython accepts every one.

  Each rung shares pyvar_wide_prelude and differs only in the indirect call,
  which is the one thing a static arity is needed for. }
function pyvar_callv5(const cb: Variant; const a0, a1, a2, a3, a4: Variant): Variant;
function pyvar_callv6(const cb: Variant; const a0, a1, a2, a3, a4, a5: Variant): Variant;
function pyvar_callv7(const cb: Variant; const a0, a1, a2, a3, a4, a5, a6: Variant): Variant;
function pyvar_callv8(const cb: Variant; const a0, a1, a2, a3, a4, a5, a6, a7: Variant): Variant;

{ Box a callable OBJECT pointer (a lambda's pyeval closure or lifted bound-fn)
  as a variant, so a lambda bound to a NAME is typed tyVariant and the name's
  call site takes the dynamic-call path at all. }
function pyvar_of_callable(p: Pointer): Variant;

{ OPEN-WORLD METHOD DISPATCH -- `o.name(args)` where the compiler could find NO
  class declaring `name`, and the receiver's static type is unknown.

  NilPy resolved such a call by scanning the classes DECLARED IN THE
  COMPILATION UNIT and refused outright when none matched. That refuses
  ordinary cross-module duck typing, which CPython compiles, and CLAUDE.md's N
  lane settles the direction: NilPy is UPWARD compatible with CPython, so
  refusing what CPython accepts is a defect. lekkerzeilen's own entry module is
  one of five that could not compile for this reason alone.

  THE MACHINERY WAS ALREADY HERE, which is the finding and not the design:
  every NilPy class carries an RTTI blob whose method table holds each method's
  NAME, code address, arity and parameter kinds (typinfo's GetInstanceRTTI plus
  PyFindMethCI above), and PyHostCall is a complete by-name invoker over it --
  the same one `hasattr` has been reading and the pyeval host bridge has been
  calling. Nothing new is reflected here; this only makes compiled code reach
  what the interpreter already reached.

  A NAME THAT IS NOT A METHOD FALLS THROUGH TO pydynattr_get, which resolves a
  dynamic attribute, a declared field, a @property and __getattr__ in CPython's
  own order -- so a `Callable` field holding a dispatch-table entry is called,
  and a genuine miss raises pylib's AttributeError with CPython's exact wording.
  The miss diagnostic is therefore NOT rewritten here: there is one of it, in
  one place, and this path borrows it.

  Arity is capped at four positional arguments, the same cap PyClassRefNew
  carries for the same marshalling reason. The compiler refuses a wider call
  with a message rather than dropping arguments. }
function pydyn_meth0(const recv: Variant; const name: AnsiString): Variant;
function pydyn_meth1(const recv: Variant; const name: AnsiString;
                     const a0: Variant): Variant;
function pydyn_meth2(const recv: Variant; const name: AnsiString;
                     const a0, a1: Variant): Variant;
function pydyn_meth3(const recv: Variant; const name: AnsiString;
                     const a0, a1, a2: Variant): Variant;
function pydyn_meth4(const recv: Variant; const name: AnsiString;
                     const a0, a1, a2, a3: Variant): Variant;
{ ...and the same dispatch carrying KEYWORD bindings. kwspec is one '|'-separated
  field per argument: the parameter's name for a keyword argument, EMPTY for a
  positional one, so `f(a, b, outside=c)` sends '||outside'. Parallel to the
  argument list because that is the shape PyHostCall's binder already takes, and
  it binds by NAME against the parameter names the RTTI records -- the same
  names a statically-typed receiver binds against. Positional-only dispatch goes
  on using pydyn_meth<n>; these exist so a keyword argument does not have to be
  a refusal. }
function pydyn_methkw1(const recv: Variant; const name, kwspec: AnsiString;
                       const a0: Variant): Variant;
function pydyn_methkw2(const recv: Variant; const name, kwspec: AnsiString;
                       const a0, a1: Variant): Variant;
function pydyn_methkw3(const recv: Variant; const name, kwspec: AnsiString;
                       const a0, a1, a2: Variant): Variant;
function pydyn_methkw4(const recv: Variant; const name, kwspec: AnsiString;
                       const a0, a1, a2, a3: Variant): Variant;

{ THE ARITY-FREE FORM, and what the frontend emits now. pydyn_meth0..4 and
  pydyn_methkw1..4 above are a LADDER, and a ladder is a cap: the frontend
  refused a fifth argument with "that path takes at most 4 arguments — annotate
  the receiver with its class to pass more", which is a real refusal of ordinary
  duck-typed code (lekkerzeilen's gfx.py has seven `gl.*` calls past it,
  `gl.tex_image_2d(target, fmt, w, h, fmt, data, level=at)` among them).

  The list is what the worker wanted all along: PyDynMethN's first act was to
  build a TPyList out of a0..a3 and hand it to PyHostCall. So taking the list
  DELETES the reason for the ladder rather than lengthening it, and the rungs
  stay only as wrappers — they are a public interface and nothing establishes
  that no program calls them.

  args is the CALLER's and is not freed here; the rungs free the one they
  build. kwspec is '|'-separated, one field per argument, empty for a positional
  one, exactly as before. }
{ print(*args, sep=, end=, file=) where the inline write does not do; None for
  a keyword not given. }
function pydc_post(const v: Variant): Variant;   { dataclasses.replace: the __post_init__ of the copy }
procedure pyprint_to(args: TPyList; const sep, end_, dest: Variant);
{ `sys.stdout = v` (fd 1) and `sys.stderr = v` (fd 2) }
procedure pysys_assign(fd: Int64; const v: Variant);
function pywith_enter(const cm: Variant): Variant;   { `with cm:`, cm of no known type }
function pydyn_methl(const recv: Variant; const name, kwspec: AnsiString;
                     args: TPyList): Variant;
{ ...and the form for `o.m(a, *xs, k=v, **d)`: the keywords in a dict. }
function pydyn_methd(const recv: Variant; const name: AnsiString;
                     args: TPyList; kw: TPyDict): Variant;
{ .format() with names or stars on a receiver only known now: a string is
  formatted, anything else has its own method called. }
function pyfmt_call(const c: Variant): Variant;

{ `__new__` of an ordinary class (compiler/pysub.inc, PySubNew) }
function pynew_raw(const cls: Variant): Variant;
{ BaseException.__new__(cls, *t) }
function pynew_exc(const cls: Variant; t: TPyList): Variant;
{ the BaseException.__init__ of what a __new__ answered, for a class with no __init__ }
procedure pynew_excargs(const o, cls: Variant; t: TPyList);
function pynew_init(const o, cls: Variant): Boolean;

implementation

const
  { Ord(TTypeKind) codes (defs.inc); the enum itself is compiler-internal and not
    visible to a builtin unit, so the reflection blob's numeric kinds are used raw. }
  TK_BOOL    = 2;
  TK_CLASS   = 6;
  TK_INT64   = 13;
  TK_DOUBLE  = 19;
  TK_VARIANT = 22;
  TK_ANSISTR = 23;   { Ord(tyAnsiString) — Exception.Create's one parameter }

  { Token kinds — plain integer consts (not an enum) so they are valid `case`
    labels; pxx rejects Ord(enumconst) as a case label. }
  PK_EOF    = 0;
  PK_NAME   = 1;
  PK_INT    = 2;
  PK_FLOAT  = 3;
  PK_STR    = 4;
  PK_BYTES  = 14;   { b'...' literal — chars are byte values }
  PK_OP     = 5;
  PK_NL     = 6;
  PK_INDENT = 7;
  PK_DEDENT = 8;
  PK_BIGINT = 9;   { integer/hex literal that overflows Int64; TkText = its text }

{ Targets whose reflected host calls go through the WORD family (see the TPW*
  types): those whose word layout was measured. wasm32 was not, and
  keeps the older route with its refusals in PyHostCall.
  bug-a-pyeval-host-calls-pass-int64-words-to-one-word-params-on-32-bit-targets }
{$ifdef CPUI386}{$define PY_HOST_WORDS}{$define PY_HOST_WORDS_HIFIRST}{$endif}
{$ifdef CPUARM}{$define PY_HOST_WORDS}{$endif}
{$ifdef CPURISCV32}{$define PY_HOST_WORDS}{$endif}
{$ifdef CPUXTENSA}{$define PY_HOST_WORDS}{$endif}
{$ifdef CPUX86_64}{$define PY_HOST_WORDS}{$endif}
{$ifdef CPUAARCH64}{$define PY_HOST_WORDS}{$endif}
type
  { Its own alias, not `builtin`'s. Every unit that needs a pointer alias
    declares one: they are deliberately NOT exported, because an alias in an
    ambient unit's interface silently re-types a user's own name of the same
    spelling -- the trap that shipped once as builtinheap's `PWord = ^NativeInt`
    outranking the builtin `PWord = ^UInt16`. This one resolved through
    `builtin`'s implementation section until that boundary was enforced
    (bug-p-a-units-implementation-section-is-visible-to-its-importers). }
  PAnsiString = ^AnsiString;
  PPyRec = ^TPyRec;
  TPyRec = record
    VType:   Int64;
    Payload: Int64;
  end;

  { pointer types for boxing/unboxing reflected fields by TTypeKind }
  PLongInt = ^LongInt;
  PByte    = ^Byte;
  PSingle  = ^Single;
  PVariant = ^Variant;

  { Trampoline thunk shapes (Self = leading Pointer). fpush/fpop carry a Double;
    everything else uses the all-Variant family below, which covers a
    NilPy-compiled host (every method param/return is a Variant) and the typed
    push/pop shapes alike — a Variant arg is passed by address, a Variant result
    via the hidden destination, both supplied by pxx's own codegen. }
  TFpushFn = procedure(self: Pointer; v: Double);
  TFpopFn  = function(self: Pointer): Double;

  { Variant-return, N Variant args (N = 0..5). }
  TVFn0 = function(self: Pointer): Variant;
  TVFn1 = function(self: Pointer; const a: Variant): Variant;
  TVFn2 = function(self: Pointer; const a, b: Variant): Variant;
  TVFn3 = function(self: Pointer; const a, b, c: Variant): Variant;
  TVFn4 = function(self: Pointer; const a, b, c, d: Variant): Variant;
  TVFn5 = function(self: Pointer; const a, b, c, d, e: Variant): Variant;
  { 6..8: an all-variant (function-object ABI) method past five arguments --
    TSP's ForceModel.accel(t, x, y, z, vx, vy, vz) reached by a star call. }
  TVFn6 = function(self: Pointer; const a, b, c, d, e, f: Variant): Variant;
  TVFn7 = function(self: Pointer; const a, b, c, d, e, f, g: Variant): Variant;
  TVFn8 = function(self: Pointer; const a, b, c, d, e, f, g, h: Variant): Variant;
  { void (procedure), N Variant args. }
  TVPr0 = procedure(self: Pointer);
  TVPr1 = procedure(self: Pointer; const a: Variant);
  TVPr2 = procedure(self: Pointer; const a, b: Variant);
  TVPr3 = procedure(self: Pointer; const a, b, c: Variant);
  TVPr4 = procedure(self: Pointer; const a, b, c, d: Variant);
  TVPr5 = procedure(self: Pointer; const a, b, c, d, e: Variant);
  TVPr6 = procedure(self: Pointer; const a, b, c, d, e, f: Variant);
  TVPr7 = procedure(self: Pointer; const a, b, c, d, e, f, g: Variant);
  TVPr8 = procedure(self: Pointer; const a, b, c, d, e, f, g, h: Variant);
  { …and the shapes a NilPy `*args` constructor has: the star slot is a TPyList
    CLASS parameter (a plain pointer), never a Variant, so it cannot ride in a
    TVPr* slot. Only the star-LAST forms exist, which is all Python allows for
    a positional `*args`. }
  { An EXCEPTION subclass inherits Exception.Create(const msg: AnsiString) and
    is constructed through it — a class VALUE holding one is the `raise cls(m)`
    registry shape, so the string arity-1 form has to exist beside the variant
    ones. }
  TSPr1 = procedure(self: Pointer; const s: AnsiString);
  TVPrS1 = procedure(self: Pointer; l: TPyList);
  TVPrS2 = procedure(self: Pointer; const a: Variant; l: TPyList);
  TVPrS3 = procedure(self: Pointer; const a, b: Variant; l: TPyList);
  TVPrS4 = procedure(self: Pointer; const a, b, c: Variant; l: TPyList);
  TVPrS5 = procedure(self: Pointer; const a, b, c, d: Variant; l: TPyList);
  TVPr9 = procedure(self: Pointer; const a, b, c, d, e, f, g, h, i: Variant);
  TVPr10 = procedure(self: Pointer; const a, b, c, d, e, f, g, h, i, j: Variant);
  TVPr11 = procedure(self: Pointer; const a, b, c, d, e, f, g, h, i, j, k: Variant);
  TVPr12 = procedure(self: Pointer; const a, b, c, d, e, f, g, h, i, j, k, l: Variant);
  { ...then `*args` and `**kw` both; with one of them, TVPrS*: both are pointers }
  TPyCtorPtrs = array[0..25] of Pointer;
  TVPrD0 = procedure(self: Pointer; l: TPyList; d: TPyDict);
  TVPrD1 = procedure(self: Pointer; const a: Variant; l: TPyList; d: TPyDict);
  TVPrD2 = procedure(self: Pointer; const a, b: Variant; l: TPyList; d: TPyDict);
  TVPrD3 = procedure(self: Pointer; const a, b, c: Variant; l: TPyList; d: TPyDict);
  TVPrD4 = procedure(self: Pointer; const a, b, c, d: Variant; l: TPyList; d: TPyDict);

  { a constructor call through a class value: its arguments, then the ctor's }
  TPyCtorArgv = array[0..23] of Variant;
  TPyCtorP2 = procedure(p0, p1: Pointer);
  TPyCtorP3 = procedure(p0, p1, p2: Pointer);
  TPyCtorP4 = procedure(p0, p1, p2, p3: Pointer);
  TPyCtorP5 = procedure(p0, p1, p2, p3, p4: Pointer);
  TPyCtorP6 = procedure(p0, p1, p2, p3, p4, p5: Pointer);
  TPyCtorP7 = procedure(p0, p1, p2, p3, p4, p5, p6: Pointer);
  TPyCtorP8 = procedure(p0, p1, p2, p3, p4, p5, p6, p7: Pointer);
  TPyCtorP9 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8: Pointer);
  TPyCtorP10 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9: Pointer);
  TPyCtorP11 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10: Pointer);
  TPyCtorP12 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11: Pointer);
  TPyCtorP13 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12: Pointer);
  TPyCtorP14 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13: Pointer);
  TPyCtorP15 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14: Pointer);
  TPyCtorP16 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15: Pointer);
  TPyCtorP17 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16: Pointer);
  TPyCtorP18 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17: Pointer);
  TPyCtorP19 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18: Pointer);
  TPyCtorP20 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19: Pointer);
  TPyCtorP21 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20: Pointer);
  TPyCtorP22 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20, p21: Pointer);
  TPyCtorP23 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20, p21, p22: Pointer);
  TPyCtorP24 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20, p21, p22, p23: Pointer);
  TPyCtorP25 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20, p21, p22, p23, p24: Pointer);
  TPyCtorP26 = procedure(p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20, p21, p22, p23, p24, p25: Pointer);
  { AnsiString-return (e.g. next_token_strict), N Variant args (0..2). }
  TSFn0 = function(self: Pointer): AnsiString;
  TSFn1 = function(self: Pointer; const a: Variant): AnsiString;
  TSFn2 = function(self: Pointer; const a, b: Variant): AnsiString;
  TSFn3 = function(self: Pointer; const a, b, c: Variant): AnsiString;
  TSFn4 = function(self: Pointer; const a, b, c, d: Variant): AnsiString;
  TSFn5 = function(self: Pointer; const a, b, c, d, e: Variant): AnsiString;
  { Int64-return, N Variant args. The families used to stop at 2 while the
    Variant and void ones went to 5, so an ordinary three-parameter method was
    refused by ARITY — `pyeval: int-return arity 3 unsupported for put` — with
    all-positional arguments. bug-pyeval-three-param-host-method-unsupported }
  { the same with the arguments' addresses, which is what `const Variant` hands over }
  TAIFn0 = function(self: Pointer): Int64;
  TAIFn1 = function(self, a: Pointer): Int64;
  TAIFn2 = function(self, a, b: Pointer): Int64;
  TAIFn3 = function(self, a, b, c: Pointer): Int64;
  TAIFn4 = function(self, a, b, c, d: Pointer): Int64;
  TASFn0 = function(self: Pointer): AnsiString;
  TASFn1 = function(self, a: Pointer): AnsiString;
  TASFn2 = function(self, a, b: Pointer): AnsiString;
  TASFn3 = function(self, a, b, c: Pointer): AnsiString;
  TASFn4 = function(self, a, b, c, d: Pointer): AnsiString;
  TIFn0 = function(self: Pointer): Int64;
  TIFn1 = function(self: Pointer; const a: Variant): Int64;
  TIFn2 = function(self: Pointer; const a, b: Variant): Int64;
  TIFn3 = function(self: Pointer; const a, b, c: Variant): Int64;
  TIFn4 = function(self: Pointer; const a, b, c, d: Variant): Int64;
  TIFn5 = function(self: Pointer; const a, b, c, d, e: Variant): Int64;
  { Double-return and CLASS/pointer-return, which had no arm at all: a host
    method answering a float or an object died on "unsupported host-call return
    kind" rather than on arity. Same Variant-argument ABI as the families above. }
  TDFn0 = function(self: Pointer): Double;
  TDFn1 = function(self: Pointer; const a: Variant): Double;
  TDFn2 = function(self: Pointer; const a, b: Variant): Double;
  TDFn3 = function(self: Pointer; const a, b, c: Variant): Double;
  TDFn4 = function(self: Pointer; const a, b, c, d: Variant): Double;
  TDFn5 = function(self: Pointer; const a, b, c, d, e: Variant): Double;
  TOFn0 = function(self: Pointer): Pointer;
  TOFn1 = function(self: Pointer; const a: Variant): Pointer;
  TOFn2 = function(self: Pointer; const a, b: Variant): Pointer;
  TOFn3 = function(self: Pointer; const a, b, c: Variant): Pointer;
  TOFn4 = function(self: Pointer; const a, b, c, d: Variant): Pointer;
  TOFn5 = function(self: Pointer; const a, b, c, d, e: Variant): Pointer;
  { Register-family shape: every param travels as ONE pointer-sized value in an
    integer register, so one set of thunk types calls them all —
    int/int64/bool/char/pointer/class directly, AnsiString as its data pointer,
    and a VARIANT as the ADDRESS of its 16-byte slot, which is precisely how pxx
    passes `const a: Variant` (see TVFn1 above: same ABI, spelled differently).

    That last one is why this is not "the pointer family" any more. It used to
    refuse a signature that MIXED a variant with scalars, and uforth's
    `define_word(name: str, native: Optional[Callable], forth_body,
    immediate: bool) -> Word` is exactly that: `native` became a variant when a
    `Callable` parameter did (bug-nilpy-bound-method-cannot-pass-through-a-
    callable-parameter), leaving the signature in neither family and every call
    dead with "unsupported param shape".
    bug-nilpy-pyeval-host-call-refuses-a-mixed-variant-and-scalar-param-shape

    Three RESULT flavours, because a result — unlike an argument — does not fit
    one register for every kind: an Int64 (ordinal / class / pointer), a Variant
    (hidden destination), an AnsiString (managed). The Int64 one used to be the
    only thunk here, so an AnsiString-returning method in this family had its
    string handle boxed by pyvar_of_int and came back as an INTEGER. }
  TPFn0 = function(self: Pointer): Int64;
  TPFn1 = function(self: Pointer; a: Int64): Int64;
  TPFn2 = function(self: Pointer; a, b: Int64): Int64;
  TPFn3 = function(self: Pointer; a, b, c: Int64): Int64;
  TPFn4 = function(self: Pointer; a, b, c, d: Int64): Int64;
  TPFn5 = function(self: Pointer; a, b, c, d, e: Int64): Int64;
  TPVFn0 = function(self: Pointer): Variant;
  TPVFn1 = function(self: Pointer; a: Int64): Variant;
  TPVFn2 = function(self: Pointer; a, b: Int64): Variant;
  TPVFn3 = function(self: Pointer; a, b, c: Int64): Variant;
  TPVFn4 = function(self: Pointer; a, b, c, d: Int64): Variant;
  TPVFn5 = function(self: Pointer; a, b, c, d, e: Int64): Variant;
  TPSFn0 = function(self: Pointer): AnsiString;
  TPSFn1 = function(self: Pointer; a: Int64): AnsiString;
  TPSFn2 = function(self: Pointer; a, b: Int64): AnsiString;
  TPSFn3 = function(self: Pointer; a, b, c: Int64): AnsiString;
  TPSFn4 = function(self: Pointer; a, b, c, d: Int64): AnsiString;
  TPSFn5 = function(self: Pointer; a, b, c, d, e: Int64): AnsiString;
{$ifdef PY_HOST_WORDS}
  { THE WORD FAMILY. pxx's own convention passes every parameter as consecutive
    machine WORDS in declaration order. On x86-64 and aarch64 that is one word
    each, a Double's bits included (measured 2026-12-26). On i386, arm32 and
    riscv32 (xtensa: see PyHostPut64) it is one per pointer-sized kind, two per Int64 AND per Double, packed --
    no even-pair padding, no separate float file. The two halves of an 8-byte
    value go lo-first on arm32 and riscv32 and HI-first on i386, whose
    left-to-right pushes put the first word highest. Measured with a probe
    calling the same callees through these thunks, 2026-11-20.

    Called with EXACTLY the callee's word count: on i386, and on arm32 past
    its four argument registers, the callee addresses its parameters from the
    far end, so a trailing filler word shifts every argument by one.

    So any order and any width of parameters goes. }
  TPWI_0 = function(self: Pointer): Int64;
  TPWI_1 = function(self: Pointer; w0: NativeInt): Int64;
  TPWI_2 = function(self: Pointer; w0, w1: NativeInt): Int64;
  TPWI_3 = function(self: Pointer; w0, w1, w2: NativeInt): Int64;
  TPWI_4 = function(self: Pointer; w0, w1, w2, w3: NativeInt): Int64;
  TPWI_5 = function(self: Pointer; w0, w1, w2, w3, w4: NativeInt): Int64;
  TPWI_6 = function(self: Pointer; w0, w1, w2, w3, w4, w5: NativeInt): Int64;
  TPWI_7 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6: NativeInt): Int64;
  TPWI_8 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7: NativeInt): Int64;
  TPWI_9 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8: NativeInt): Int64;
  TPWI_10 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9: NativeInt): Int64;
  TPWI_11 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10: NativeInt): Int64;
  TPWI_12 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11: NativeInt): Int64;
  TPWI_13 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12: NativeInt): Int64;
  TPWI_14 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13: NativeInt): Int64;
  TPWI_15 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14: NativeInt): Int64;
  TPWI_16 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15: NativeInt): Int64;
  TPWI_17 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16: NativeInt): Int64;
  TPWI_18 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17: NativeInt): Int64;
  TPWI_19 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18: NativeInt): Int64;
  TPWI_20 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19: NativeInt): Int64;
  TPWI_21 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20: NativeInt): Int64;
  TPWI_22 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21: NativeInt): Int64;
  TPWI_23 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22: NativeInt): Int64;
  TPWI_24 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23: NativeInt): Int64;
  TPWI_25 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23, w24: NativeInt): Int64;
  TPWI_26 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23, w24, w25: NativeInt): Int64;
  TPWV_0 = function(self: Pointer): Variant;
  TPWV_1 = function(self: Pointer; w0: NativeInt): Variant;
  TPWV_2 = function(self: Pointer; w0, w1: NativeInt): Variant;
  TPWV_3 = function(self: Pointer; w0, w1, w2: NativeInt): Variant;
  TPWV_4 = function(self: Pointer; w0, w1, w2, w3: NativeInt): Variant;
  TPWV_5 = function(self: Pointer; w0, w1, w2, w3, w4: NativeInt): Variant;
  TPWV_6 = function(self: Pointer; w0, w1, w2, w3, w4, w5: NativeInt): Variant;
  TPWV_7 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6: NativeInt): Variant;
  TPWV_8 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7: NativeInt): Variant;
  TPWV_9 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8: NativeInt): Variant;
  TPWV_10 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9: NativeInt): Variant;
  TPWV_11 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10: NativeInt): Variant;
  TPWV_12 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11: NativeInt): Variant;
  TPWV_13 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12: NativeInt): Variant;
  TPWV_14 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13: NativeInt): Variant;
  TPWV_15 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14: NativeInt): Variant;
  TPWV_16 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15: NativeInt): Variant;
  TPWV_17 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16: NativeInt): Variant;
  TPWV_18 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17: NativeInt): Variant;
  TPWV_19 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18: NativeInt): Variant;
  TPWV_20 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19: NativeInt): Variant;
  TPWV_21 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20: NativeInt): Variant;
  TPWV_22 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21: NativeInt): Variant;
  TPWV_23 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22: NativeInt): Variant;
  TPWV_24 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23: NativeInt): Variant;
  TPWV_25 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23, w24: NativeInt): Variant;
  TPWV_26 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16, w17, w18, w19, w20, w21, w22, w23, w24, w25: NativeInt): Variant;
  TPWS_0 = function(self: Pointer): AnsiString;
  TPWS_1 = function(self: Pointer; w0: NativeInt): AnsiString;
  TPWS_2 = function(self: Pointer; w0, w1: NativeInt): AnsiString;
  TPWS_3 = function(self: Pointer; w0, w1, w2: NativeInt): AnsiString;
  TPWS_4 = function(self: Pointer; w0, w1, w2, w3: NativeInt): AnsiString;
  TPWS_5 = function(self: Pointer; w0, w1, w2, w3, w4: NativeInt): AnsiString;
  TPWS_6 = function(self: Pointer; w0, w1, w2, w3, w4, w5: NativeInt): AnsiString;
  TPWS_7 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6: NativeInt): AnsiString;
  TPWS_8 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7: NativeInt): AnsiString;
  TPWS_9 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8: NativeInt): AnsiString;
  TPWS_10 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9: NativeInt): AnsiString;
  TPWS_11 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10: NativeInt): AnsiString;
  TPWS_12 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11: NativeInt): AnsiString;
  TPWS_13 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12: NativeInt): AnsiString;
  TPWS_14 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13: NativeInt): AnsiString;
  TPWS_15 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14: NativeInt): AnsiString;
  TPWS_16 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15: NativeInt): AnsiString;
  TPWS_17 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16: NativeInt): AnsiString;
  TPWD_0 = function(self: Pointer): Double;
  TPWD_1 = function(self: Pointer; w0: NativeInt): Double;
  TPWD_2 = function(self: Pointer; w0, w1: NativeInt): Double;
  TPWD_3 = function(self: Pointer; w0, w1, w2: NativeInt): Double;
  TPWD_4 = function(self: Pointer; w0, w1, w2, w3: NativeInt): Double;
  TPWD_5 = function(self: Pointer; w0, w1, w2, w3, w4: NativeInt): Double;
  TPWD_6 = function(self: Pointer; w0, w1, w2, w3, w4, w5: NativeInt): Double;
  TPWD_7 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6: NativeInt): Double;
  TPWD_8 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7: NativeInt): Double;
  TPWD_9 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8: NativeInt): Double;
  TPWD_10 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9: NativeInt): Double;
  TPWD_11 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10: NativeInt): Double;
  TPWD_12 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11: NativeInt): Double;
  TPWD_13 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12: NativeInt): Double;
  TPWD_14 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13: NativeInt): Double;
  TPWD_15 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14: NativeInt): Double;
  TPWD_16 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15: NativeInt): Double;
  TPWD_17 = function(self: Pointer; w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15, w16: NativeInt): Double;
{$endif}

  { THE MIXED FAMILY: a host method with DOUBLE parameters beside pointer-class
    ones -- `def at(self, x, z, outside=77.5)` once the call-site typing made
    `outside` a Double, or any annotated `t: float`. Unsupported until
    2026-09-16 ("unsupported param shape", Halt) because every thunk above
    takes Int64 only. The SysV ABI assigns integer-class and SSE-class
    arguments to two INDEPENDENT register files, in order of appearance
    within each class, so the callee's interleaving does not matter: a method
    with m pointer-class and k double parameters is called through the one
    thunk whose Int64s come first and Doubles second. m + k <= 5, no stack
    arguments. Four result flavours as above, plus Double (a double result
    with n > 0 read rax before this and was wrong). }
  TPMD_0_0 = function(self: Pointer): Double;
  TPMV_0_1 = function(self: Pointer; d0: Double): Variant;
  TPMS_0_1 = function(self: Pointer; d0: Double): AnsiString;
  TPMI_0_1 = function(self: Pointer; d0: Double): Int64;
  TPMD_0_1 = function(self: Pointer; d0: Double): Double;
  TPMV_0_2 = function(self: Pointer; d0, d1: Double): Variant;
  TPMS_0_2 = function(self: Pointer; d0, d1: Double): AnsiString;
  TPMI_0_2 = function(self: Pointer; d0, d1: Double): Int64;
  TPMD_0_2 = function(self: Pointer; d0, d1: Double): Double;
  TPMV_0_3 = function(self: Pointer; d0, d1, d2: Double): Variant;
  TPMS_0_3 = function(self: Pointer; d0, d1, d2: Double): AnsiString;
  TPMI_0_3 = function(self: Pointer; d0, d1, d2: Double): Int64;
  TPMD_0_3 = function(self: Pointer; d0, d1, d2: Double): Double;
  TPMV_0_4 = function(self: Pointer; d0, d1, d2, d3: Double): Variant;
  TPMS_0_4 = function(self: Pointer; d0, d1, d2, d3: Double): AnsiString;
  TPMI_0_4 = function(self: Pointer; d0, d1, d2, d3: Double): Int64;
  TPMD_0_4 = function(self: Pointer; d0, d1, d2, d3: Double): Double;
  TPMV_0_5 = function(self: Pointer; d0, d1, d2, d3, d4: Double): Variant;
  TPMS_0_5 = function(self: Pointer; d0, d1, d2, d3, d4: Double): AnsiString;
  TPMI_0_5 = function(self: Pointer; d0, d1, d2, d3, d4: Double): Int64;
  TPMD_0_5 = function(self: Pointer; d0, d1, d2, d3, d4: Double): Double;
  TPMD_1_0 = function(self: Pointer; a0: Int64): Double;
  TPMV_1_1 = function(self: Pointer; a0: Int64; d0: Double): Variant;
  TPMS_1_1 = function(self: Pointer; a0: Int64; d0: Double): AnsiString;
  TPMI_1_1 = function(self: Pointer; a0: Int64; d0: Double): Int64;
  TPMD_1_1 = function(self: Pointer; a0: Int64; d0: Double): Double;
  TPMV_1_2 = function(self: Pointer; a0: Int64; d0, d1: Double): Variant;
  TPMS_1_2 = function(self: Pointer; a0: Int64; d0, d1: Double): AnsiString;
  TPMI_1_2 = function(self: Pointer; a0: Int64; d0, d1: Double): Int64;
  TPMD_1_2 = function(self: Pointer; a0: Int64; d0, d1: Double): Double;
  TPMV_1_3 = function(self: Pointer; a0: Int64; d0, d1, d2: Double): Variant;
  TPMS_1_3 = function(self: Pointer; a0: Int64; d0, d1, d2: Double): AnsiString;
  TPMI_1_3 = function(self: Pointer; a0: Int64; d0, d1, d2: Double): Int64;
  TPMD_1_3 = function(self: Pointer; a0: Int64; d0, d1, d2: Double): Double;
  TPMV_1_4 = function(self: Pointer; a0: Int64; d0, d1, d2, d3: Double): Variant;
  TPMS_1_4 = function(self: Pointer; a0: Int64; d0, d1, d2, d3: Double): AnsiString;
  TPMI_1_4 = function(self: Pointer; a0: Int64; d0, d1, d2, d3: Double): Int64;
  TPMD_1_4 = function(self: Pointer; a0: Int64; d0, d1, d2, d3: Double): Double;
  TPMD_2_0 = function(self: Pointer; a0, a1: Int64): Double;
  TPMV_2_1 = function(self: Pointer; a0, a1: Int64; d0: Double): Variant;
  TPMS_2_1 = function(self: Pointer; a0, a1: Int64; d0: Double): AnsiString;
  TPMI_2_1 = function(self: Pointer; a0, a1: Int64; d0: Double): Int64;
  TPMD_2_1 = function(self: Pointer; a0, a1: Int64; d0: Double): Double;
  TPMV_2_2 = function(self: Pointer; a0, a1: Int64; d0, d1: Double): Variant;
  TPMS_2_2 = function(self: Pointer; a0, a1: Int64; d0, d1: Double): AnsiString;
  TPMI_2_2 = function(self: Pointer; a0, a1: Int64; d0, d1: Double): Int64;
  TPMD_2_2 = function(self: Pointer; a0, a1: Int64; d0, d1: Double): Double;
  TPMV_2_3 = function(self: Pointer; a0, a1: Int64; d0, d1, d2: Double): Variant;
  TPMS_2_3 = function(self: Pointer; a0, a1: Int64; d0, d1, d2: Double): AnsiString;
  TPMI_2_3 = function(self: Pointer; a0, a1: Int64; d0, d1, d2: Double): Int64;
  TPMD_2_3 = function(self: Pointer; a0, a1: Int64; d0, d1, d2: Double): Double;
  TPMD_3_0 = function(self: Pointer; a0, a1, a2: Int64): Double;
  TPMV_3_1 = function(self: Pointer; a0, a1, a2: Int64; d0: Double): Variant;
  TPMS_3_1 = function(self: Pointer; a0, a1, a2: Int64; d0: Double): AnsiString;
  TPMI_3_1 = function(self: Pointer; a0, a1, a2: Int64; d0: Double): Int64;
  TPMD_3_1 = function(self: Pointer; a0, a1, a2: Int64; d0: Double): Double;
  TPMV_3_2 = function(self: Pointer; a0, a1, a2: Int64; d0, d1: Double): Variant;
  TPMS_3_2 = function(self: Pointer; a0, a1, a2: Int64; d0, d1: Double): AnsiString;
  TPMI_3_2 = function(self: Pointer; a0, a1, a2: Int64; d0, d1: Double): Int64;
  TPMD_3_2 = function(self: Pointer; a0, a1, a2: Int64; d0, d1: Double): Double;
  TPMD_4_0 = function(self: Pointer; a0, a1, a2, a3: Int64): Double;
  TPMV_4_1 = function(self: Pointer; a0, a1, a2, a3: Int64; d0: Double): Variant;
  TPMS_4_1 = function(self: Pointer; a0, a1, a2, a3: Int64; d0: Double): AnsiString;
  TPMI_4_1 = function(self: Pointer; a0, a1, a2, a3: Int64; d0: Double): Int64;
  TPMD_4_1 = function(self: Pointer; a0, a1, a2, a3: Int64; d0: Double): Double;
  TPMD_5_0 = function(self: Pointer; a0, a1, a2, a3, a4: Int64): Double;

{ ---- variant makers (build via pointer writes -> safe as functions) ---- }

function MakeFloat(d: Double): Variant;
var r: PPyRec;
begin
  r := PPyRec(@Result);
  r^.VType := 3;               { VT_DOUBLE }
  PDouble(@r^.Payload)^ := d;
end;

function MakeStr(const s: AnsiString): Variant;
var r: PPyRec;
begin
  r := PPyRec(@Result);
  r^.VType := 6;               { VT_STRING }
  PAnsiString(@r^.Payload)^ := s;
end;

function MakeNone: Variant;
var r: PPyRec;
begin
  r := PPyRec(@Result);
  r^.VType := 0; r^.Payload := 0;
end;

{ box a CLASS (its RTTI blob address) as a VT_CLASSREF variant — a NilPy class
  used as a VALUE. No retain: the payload is a static data address, not a heap
  block, so the clear/retain emitters must leave tag 11 alone. }
function PyBoxClassRef(p: Pointer): Variant;
var r: PPyRec;
begin
  PyEvalDispatchWitness := @PyEvalDispatchMark;   { a callable value exists (see PyEvalDispatchMark) }
  r := PPyRec(@Result);
  r^.VType := 11; r^.Payload := Int64(p);
end;

function pyclassref_is(const cb: Variant): Boolean;
begin
  pyclassref_is := (PPyRec(@cb)^.VType = 11) and (PPyRec(@cb)^.Payload <> 0);
end;

{ box a class/object pointer as a VT_OBJECT variant }
function PyBoxObj(p: Pointer): Variant;
var r: PPyRec;
begin
  r := PPyRec(@Result);
  r^.VType := 7; r^.Payload := Int64(p);
  if p = nil then r^.VType := 0;
  { slot takes its own +1 (magic-guarded; see the borrow-everywhere note in
    feature-nilpy-object-reclamation slice 2) }
  PXXObjRetain(p);
end;

{ box an object this routine just CREATED: the construction's +1 becomes the
  slot's, so no retain. PyBoxObj's extra +1 on a fresh object was a reference
  nobody held and nobody dropped -- every list, dict, tuple or instance an
  exec'd body built outlived its last binding (uforth's TYPE kept ~20 blocks
  per call). Only for a pointer whose creation is visible at the call site. }
function PyBoxObjNew(p: Pointer): Variant;
var r: PPyRec;
begin
  r := PPyRec(@Result);
  r^.VType := 7; r^.Payload := Int64(p);
  if p = nil then r^.VType := 0;
end;

{ ---- promotable-int (bignum) integer layer --------------------------------

  Python ints are arbitrary precision. pyeval keeps them as Int64 while they fit
  and PROMOTES to promocore.pas's bignum on overflow — the value's variant simply
  changes shape (VT_INT64 <-> VT_PROMO_INT64). Bignum is a TRANSIENT intermediate
  (the double-cell MATH words compute a 128-bit product then mask/shift it back
  into two 64-bit cells before push); the Forth stack itself stays 64-bit. Only
  the ~13 MATH words ever trigger it, so the Int64 fast path is untouched.

  Overhead is a non-issue: the tree-walker re-parses per call and dominates; the
  promo path engages only on actual overflow. Bitwise `&`/`<<`/`>>` reduce to
  mod/mul/div by powers of two (the only forms the corpus uses); a general bignum
  bitwise-and with a non-power-of-2 mask is unsupported and errors clearly. }

const VT_PROMO = 8193;   { VT_PROMO_INT64_TAG — a bignum boxed in a variant }

function IsPromoV(const v: Variant): Boolean;
begin IsPromoV := PPyRec(@v)^.VType = VT_PROMO; end;

function IsIntishV(const v: Variant): Boolean;
var t: Int64;
begin
  t := PPyRec(@v)^.VType;
  IsIntishV := (t = 1) or (t = 2) or (t = 4) or (t = VT_PROMO);
end;

{ Int64 value of any int-ish variant, promo included (a promo that exceeds
  Int64 narrows mod 2^64, two's complement — callers coerce only where a
  64-bit cell is expected, and the wrap is what keeps the masked-cell idiom an
  identity; the CHECKED PXXPromoToInt64 trapped mid-idiom). }
function PyToI64(const v: Variant): Int64;
var s: array[0..1] of NativeInt;
begin
  if IsPromoV(v) then
  begin
    PXXPromoInit(@s); PXXPromoFromVariant(@s, @v);
    PyToI64 := PXXPromoToInt64Wrap(@s);
    PXXPromoClear(@s);
  end
  else PyToI64 := pyvar_to_int(v);
end;

{ NOTE — these return Variant via a `var res` out-param, NEVER as a function
  result. A Variant function whose Result is assigned from another Variant call
  corrupts the value under the current codegen (the NRVO forward bug — see the
  unit header); a var-out procedure sidesteps it. So `res := pyvar_of_int(x)` and
  `PromoOp(a,b,op,res)` are safe here, where `Result := pyvar_of_int(x)` would not
  be. }

{ a op b through promotable-int; the result auto-demotes to VT_INT64 when it
  fits (PXXPromoToVariant), so bignum never lingers once it is back in range.
  op: 1 add, 2 sub, 3 mul, 4 floordiv, 5 mod, 6 and, 7 or, 8 xor,
  9 shl, 10 shr (the bitwise five have Python two's-complement semantics). }
procedure PromoOp(const a, b: Variant; op: Integer; var res: Variant);
var pa, pb, pr: array[0..1] of NativeInt;
begin
  PXXPromoInit(@pa); PXXPromoInit(@pb); PXXPromoInit(@pr);
  PXXPromoFromVariant(@pa, @a);
  PXXPromoFromVariant(@pb, @b);
  if op = 1 then PXXPromoAdd(@pr, @pa, @pb)
  else if op = 2 then PXXPromoSub(@pr, @pa, @pb)
  else if op = 3 then PXXPromoMul(@pr, @pa, @pb)
  else if op = 4 then PXXPromoDiv(@pr, @pa, @pb)
  else if op = 6 then PXXPromoAnd(@pr, @pa, @pb)
  else if op = 7 then PXXPromoOr(@pr, @pa, @pb)
  else if op = 8 then PXXPromoXor(@pr, @pa, @pb)
  else if op = 9 then PXXPromoShl(@pr, @pa, @pb)
  else if op = 10 then PXXPromoShr(@pr, @pa, @pb)
  else PXXPromoMod(@pr, @pa, @pb);
  PXXPromoToVariant(@res, @pr);
  PXXPromoClear(@pa); PXXPromoClear(@pb); PXXPromoClear(@pr);
end;

function PromoCmp(const a, b: Variant): Int64;
var pa, pb: array[0..1] of NativeInt;
begin
  PXXPromoInit(@pa); PXXPromoInit(@pb);
  PXXPromoFromVariant(@pa, @a); PXXPromoFromVariant(@pb, @b);
  PromoCmp := PXXPromoCmp(@pa, @pb);
  PXXPromoClear(@pa); PXXPromoClear(@pb);
end;

{ 2^k as a variant (Int64 while it fits, else promo). }
procedure Pow2V(k: Int64; var res: Variant);
var s, t: array[0..1] of NativeInt; i: Int64;
begin
  if (k >= 0) and (k < 62) then begin res := pyvar_of_int(Int64(1) shl k); Exit; end;
  PXXPromoInit(@s); PXXPromoInit(@t); PXXPromoFromInt(@s, 1);
  i := 1;
  while i <= k do begin PXXPromoMulInt(@t, @s, 2); PXXPromoCopy(@s, @t); i := i + 1; end;
  PXXPromoToVariant(@res, @s);
  PXXPromoClear(@s); PXXPromoClear(@t);
end;

procedure PyIAdd(const a, b: Variant; var res: Variant);
var ia, ib, s: Int64;
begin
  if IsPromoV(a) or IsPromoV(b) then begin PromoOp(a, b, 1, res); Exit; end;
  ia := pyvar_to_int(a); ib := pyvar_to_int(b); s := ia + ib;
  if ((ib > 0) and (s < ia)) or ((ib < 0) and (s > ia)) then PromoOp(a, b, 1, res)
  else res := pyvar_of_int(s);
end;

procedure PyISub(const a, b: Variant; var res: Variant);
var ia, ib, s: Int64;
begin
  if IsPromoV(a) or IsPromoV(b) then begin PromoOp(a, b, 2, res); Exit; end;
  ia := pyvar_to_int(a); ib := pyvar_to_int(b); s := ia - ib;
  if ((ib < 0) and (s < ia)) or ((ib > 0) and (s > ia)) then PromoOp(a, b, 2, res)
  else res := pyvar_of_int(s);
end;

procedure PyIMul(const a, b: Variant; var res: Variant);
var ia, ib, r: Int64;
begin
  if IsPromoV(a) or IsPromoV(b) then begin PromoOp(a, b, 3, res); Exit; end;
  ia := pyvar_to_int(a); ib := pyvar_to_int(b);
  { the div-based overflow probe below itself SIGFPEs when r = Low(Int64) and
    ia = -1 (hardware idiv overflow), so the -1 multiplier is decided here:
    it overflows only for ib = Low(Int64). }
  if ia = -1 then
  begin
    if ib = Low(Int64) then PromoOp(a, b, 3, res)
    else res := pyvar_of_int(-ib);
    Exit;
  end;
  r := ia * ib;
  if (ia <> 0) and (r div ia <> ib) then PromoOp(a, b, 3, res)
  else res := pyvar_of_int(r);
end;

{ Python's floor division and modulo, big integers and a zero divisor included. }
procedure PyIFloorDiv(const a, b: Variant; var res: Variant);
var r: Variant;
begin
  if (not IsPromoV(a)) and (not IsPromoV(b)) and (pyvar_to_int(b) = -1) then
    PyISub(pyvar_of_int(0), a, res)   { Low(Int64) // -1 is past Int64 }
  else
  begin
    r := pyfloordiv_v(a, b);
    res := r;
  end;
end;

procedure PyIMod(const a, b: Variant; var res: Variant);
var r: Variant;
begin
  if (not IsPromoV(a)) and (not IsPromoV(b)) and (pyvar_to_int(b) = -1) then
    res := pyvar_of_int(0)
  else
  begin
    r := pymod_v(a, b);
    res := r;
  end;
end;

{ `a << n` == a * 2^n; routed through PyIMul so overflow auto-promotes. }
procedure PyIShl(const a, nv: Variant; var res: Variant);
var p: Variant;
begin
  Pow2V(PyToI64(nv), p);
  PyIMul(a, p, res);
end;

{ `a >> n` == floor(a / 2^n) (Python arithmetic shift). Promo -> the promo
  runtime's arithmetic shr; Int64 -> the existing sign-propagating shift. }
procedure PyIShr(const a, nv: Variant; var res: Variant);
begin
  if IsPromoV(a) then PromoOp(a, nv, 10, res)
  else res := pyshr_v(a, nv);
end;

{ `a & b`. Both Int64 -> plain and (Int64 AND is already two's complement).
  A promo side -> the promo runtime's bitwise AND (Python two's-complement
  fixed-width view), which makes `-2 & 0xFFFFFFFFFFFFFFFF` the positive
  unsigned reading — the earlier mask-only mod-2^k rewrite kept the SIGN of a
  negative operand (Pascal mod truncates) and broke exactly those cells. }
procedure PyIBitAnd(const a, b: Variant; var res: Variant);
begin
  if (not IsPromoV(a)) and (not IsPromoV(b)) then
    res := pyvar_of_int(pyvar_to_int(a) and pyvar_to_int(b))
  else
    PromoOp(a, b, 6, res);
end;

procedure PyIBitOr(const a, b: Variant; var res: Variant);
begin
  if (not IsPromoV(a)) and (not IsPromoV(b)) then
    res := pyvar_of_int(pyvar_to_int(a) or pyvar_to_int(b))
  else
    PromoOp(a, b, 7, res);
end;

procedure PyIBitXor(const a, b: Variant; var res: Variant);
begin
  if (not IsPromoV(a)) and (not IsPromoV(b)) then
    res := pyvar_of_int(pyvar_to_int(a) xor pyvar_to_int(b))
  else
    PromoOp(a, b, 8, res);
end;

function PyIEq(const a, b: Variant): Boolean;
begin
  if IsPromoV(a) or IsPromoV(b) then PyIEq := PromoCmp(a, b) = 0
  else PyIEq := pyeq_v(a, b);
end;

{ `is` identity, plus the compiled Optional[str] narrowing: a host method typed
  Optional[str] returns None as an EMPTY AnsiString across the trampoline (the
  documented sentinel), so `tok is None` must accept '' — without it EXTRA.UFO's
  `.( ` loop (`tok = vm.next_token(); if tok is None: break`) never saw the end
  of the line and re-spun the tokenizer forever. }
function PyIsIdentity(const a, b: Variant): Boolean;
begin
  if ((PPyRec(@a)^.VType = 0) and (PPyRec(@b)^.VType = 6) and
      (PPyAnsiString(@PPyRec(@b)^.Payload)^ = '')) or
     ((PPyRec(@b)^.VType = 0) and (PPyRec(@a)^.VType = 6) and
      (PPyAnsiString(@PPyRec(@a)^.Payload)^ = '')) then
    PyIsIdentity := True
  else
    PyIsIdentity := PyIEq(a, b);
end;

{ Parse an integer/hex literal that overflowed Int64 into a promo variant. }
procedure PyBigLit(const text: AnsiString; var res: Variant);
var s, t: array[0..1] of NativeInt; i, n: Integer; c: Char; d, base: Int64; isHex: Boolean;
begin
  PXXPromoInit(@s); PXXPromoInit(@t);
  n := Length(text); i := 1; isHex := False;
  if (n >= 2) and (text[1] = '0') and ((text[2] = 'x') or (text[2] = 'X')) then
  begin isHex := True; i := 3; base := 16; end
  else base := 10;
  PXXPromoFromInt(@s, 0);
  while i <= n do
  begin
    c := text[i];
    if c <> '_' then
    begin
      if isHex then
      begin
        if (c >= '0') and (c <= '9') then d := Ord(c) - Ord('0')
        else if (c >= 'a') and (c <= 'f') then d := Ord(c) - Ord('a') + 10
        else d := Ord(c) - Ord('A') + 10;
      end
      else
        d := Ord(c) - Ord('0');
      { s := s*base + d, via a temp to avoid dst/src aliasing }
      PXXPromoMulInt(@t, @s, base);
      PXXPromoAddInt(@s, @t, d);
    end;
    i := i + 1;
  end;
  PXXPromoToVariant(@res, @s);
  PXXPromoClear(@s); PXXPromoClear(@t);
end;

{ ---- host-call trampoline ---- }

{ Case-insensitive method lookup over the class hierarchy. GetMethInfoByName is
  case-SENSITIVE, but Pascal identifiers are case-insensitive and the Python
  corpus spells calls lowercase (`pop`) against methods RTTI records as declared
  (`Pop`), so the bridge must fold case. }
function PyLowerStr(const s: AnsiString): AnsiString;
var i: Integer; c: Char;
begin
  Result := s;
  for i := 1 to Length(Result) do
  begin
    c := Result[i];
    if (c >= 'A') and (c <= 'Z') then Result[i] := Chr(Ord(c) + 32);
  end;
end;

{ Case-insensitive string equality with NO allocation — the previous
  lowercase-both-then-compare cost two fresh PXXStrFromLit buffers per call,
  and PyFindMethCI runs once per host-method dispatch (the doloop leak the
  valgrind libc-heap profile attributed to PyHostCall). }
function PyEqCI(const a, b: AnsiString): Boolean;
var i, n: Integer; ca, cb: Char;
begin
  n := Length(a);
  if n <> Length(b) then begin PyEqCI := False; Exit; end;
  for i := 1 to n do
  begin
    ca := a[i]; cb := b[i];
    if (ca >= 'A') and (ca <= 'Z') then ca := Chr(Ord(ca) + 32);
    if (cb >= 'A') and (cb <= 'Z') then cb := Chr(Ord(cb) + 32);
    if ca <> cb then begin PyEqCI := False; Exit; end;
  end;
  PyEqCI := True;
end;

{ A (class, name) -> descriptor cache for the by-name lookups a dynamic call
  or attribute access makes on EVERY evaluation. lekkerzeilen's
  `canopy.at(x, z)` through a variant receiver walked the class's method
  table comparing names each call; PyFindMethCI + PyNameEqAt were ~4% of a
  frame between them.

  THREAD-SAFE BY CONSTRUCTION, without a lock: a slot holds ONE pointer to an
  immutable record {Cls, Hit}, published with a single aligned word store, so
  a reader sees either nil or a whole record. Records are written once and
  never freed or reused, and a slot is only ever filled while EMPTY -- so the
  cache is bounded (PY_LK_SLOTS records; a racing double fill leaks one) and
  an entry never changes under a reader. A hit is still VERIFIED by name
  against the descriptor it returns, so the slot index (which hashes the
  name's CONTENT -- see PyAttrLkIndex in pylib) only decides where to look,
  never what is true. A method MISS is cached too, with the record's own
  copy of the name to verify against (NameP); a field miss is not. }
{$ifdef PXX_ESP_TARGET}
const PY_LK_SLOTS = 256;    { ESP: 1 KB, not 8 KB of SRAM. feature-a-esp-sizes-the-nilpy-lookup-caches-for-sram }
{$else}
const PY_LK_SLOTS = 2048;
{$endif}
type PPyLkRec = ^TPyLkRec;
     TPyLkRec = record Cls: Pointer; Hit: Pointer; Kind: NativeInt; NameP: Pointer; end;
const PY_LK_PROBE = 4;      { slots tried from the hashed one: two pairs on one slot walked the class at every call }
var PyLkSlot: array[0..PY_LK_SLOTS - 1] of PPyLkRec;

function PyLkIndex(cls: Pointer; const name: AnsiString; kind: NativeInt): NativeInt;
begin
  Result := PyAttrLkIndex(cls, name, kind) and (PY_LK_SLOTS - 1);
end;

procedure PyLkPut(idx: NativeInt; cls, hit: Pointer; kind: NativeInt;
                  const name: AnsiString);
var r: PPyLkRec; n: NativeInt; np: Pointer;
begin
  if PyLkSlot[idx] <> nil then Exit;
  { verified against its own copy of the name: a miss has no other, and a
    method may have been found under another spelling }
  n := Length(name);
  np := GetMem(8 + n);
  PInt64(np)^ := n;
  if n > 0 then Move(Pointer(name)^, PByte(NativeInt(np) + 8)^, n);
  r := PPyLkRec(GetMem(SizeOf(TPyLkRec)));
  r^.Cls := cls;
  r^.Hit := hit;
  { the KIND is part of the key: a method and a field hash into the SAME
    slots, and a field descriptor read as a method's (or the reverse) is a
    different record layout, not a miss }
  r^.Kind := kind;
  r^.NameP := np;
  PyLkSlot[idx] := r;
end;

function PyFindMethCISlow(cls: PClassRTTI; const name: AnsiString): PMethInfo; forward;

function PyFindMethCI(cls: PClassRTTI; const name: AnsiString): PMethInfo;
var idx: NativeInt; r: PPyLkRec; t: Integer;
begin
  idx := PyLkIndex(cls, name, 0);
  for t := 1 to PY_LK_PROBE do
  begin
    r := PyLkSlot[idx];
    if r = nil then Break;
    if (r^.Cls = Pointer(cls)) and (r^.Kind = 0) then
      if PyNameEqAt(r^.NameP, name, False) then
      begin
        Result := PMethInfo(r^.Hit);
        Exit;
      end;
    idx := (idx + 1) and (PY_LK_SLOTS - 1);
  end;
  Result := PyFindMethCISlow(cls, name);
  PyLkPut(idx, cls, Result, 0, name);
end;

{ GetFieldPtr through the same cache (kind 1). }
function PyFieldPtrCached(obj: Pointer; cls: PClassRTTI; const name: AnsiString;
                          var kind: Int64): Pointer;
var idx: NativeInt; r: PPyLkRec; fi: PFieldInfo; t: Integer;
begin
  idx := PyLkIndex(cls, name, 1);
  fi := nil;
  for t := 1 to PY_LK_PROBE do
  begin
    r := PyLkSlot[idx];
    if r = nil then Break;
    if (r^.Cls = Pointer(cls)) and (r^.Kind = 1) and
       (r^.Hit <> nil) and (PFieldInfo(r^.Hit)^.NamePtr^ = name) then
    begin
      fi := PFieldInfo(r^.Hit);
      Break;
    end;
    idx := (idx + 1) and (PY_LK_SLOTS - 1);
  end;
  if fi = nil then
  begin
    fi := GetFieldInfoByName(cls, name);
    if fi <> nil then PyLkPut(idx, cls, fi, 1, name);
  end;
  kind := 0;
  Result := nil;
  if fi = nil then Exit;
  kind := fi^.TypeKind;
  Result := @PUInt8(obj)[fi^.Offset];
end;

function PyFindMethCISlow(cls: PClassRTTI; const name: AnsiString): PMethInfo;
var curr: PClassRTTI; meths: PMethInfo; i, fold: Integer;
begin
  PyFindMethCISlow := nil;
  for fold := 0 to 1 do
  begin
    curr := cls;
    while curr <> nil do
    begin
      if curr^.MethCount > 0 then
      begin
        meths := curr^.MethsPtr;
        for i := 0 to Integer(curr^.MethCount) - 1 do
          { The `meths[i].NamePtr^` (^AnsiString deref) to a `const AnsiString`
            param no longer leaks: the isNilPy arg lowering now owns a
            managed-string deref arg via a hidden local (ir.inc,
            bug-a-nilpy-managed-deref-to-const-arg-leaks). The earlier per-site
            `mn := NamePtr^` bind is therefore unnecessary. }
          if PyNameEqAt(meths[i].NamePtr, name, fold = 1) then
          begin
            PyFindMethCISlow := PyGenTwin(curr, @meths[i]);
            Exit;
          end;
      end;
      curr := PClassRTTI(curr^.ParentRTTI);
    end;
  end;
end;

{ Reorder `args` so a KEYWORD argument lands on the parameter it names.

  pyeval had the keyword's name and nothing to match it against — the method
  RTTI carried param kinds and arity but no names — so ParseArgs appended
  kwargs POSITIONALLY and `w.insert(chars=x, index=y)` silently bound them
  swapped. Tk discarded the call and printed nothing; no error either way
  (bug-nilpy-pyeval-fallback-still-binds-host-kwargs-by-position). The names now
  live in the second half of the param block (see rtti_emit.inc), which is what
  makes this possible at all.

  `kwNames` is parallel to `args`: entry i is the keyword arg i was written
  with, or '' if it was positional. CPython's rule: positionals fill left to
  right, then each keyword goes to its own parameter.

  A GAP — a keyword targeting parameter 3 while 2 has no value — is filled
  from the callee's signature defaults when it has them, and otherwise refused
  loudly rather than guessed. The marshaller below can only express omitted
  TRAILING params (it tests `(i-1) >= nargs` against a dense list), so a gap has
  no representation; inventing a filler would put this straight back into the
  silent-wrong-argument class the whole ticket is about. }
procedure PyBindHostKwArgs(args, kwNames: TPyList; mi: PMethInfo;
                           n: Integer; const mname: AnsiString);
var i, p, cnt, arity, tgt, nextPos, maxIdx: Integer;
    anyKw: Boolean;
    nm: AnsiString;
    pk: PInt64;
    sig: Pointer;
    src: TPyList;
    rest: TPyDict; restv: Variant;
    seen: array[0..31] of Boolean;
begin
  if (kwNames = nil) or (args = nil) then Exit;
  cnt := args.count;
  if (cnt = 0) or (kwNames.count <> cnt) then Exit;
  anyKw := False;
  for i := 0 to cnt - 1 do
    if pystr_of(kwNames.at(i)) <> '' then begin anyKw := True; Break; end;
  if not anyKw then Exit;
  pk := PInt64(mi^.ParamKinds);
  if (pk = nil) or (n <= 0) or (n > 31) then Exit;
  arity := Integer(mi^.Arity);
  { the signature record, when the method has one: the source of defaults for a
    slot a keyword skips (nil leaves pysig_default_slot answering nil) }
  sig := nil;
  if (mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0 then
    sig := Pointer(NativeInt(pk[2 * (n + 1)]));

  for p := 0 to n - 1 do seen[p] := False;
  src := TPyList.Create;
  for i := 0 to cnt - 1 do src.append(args.at(i));
  { a runtime method that collects (its last parameter is `pykw: TPyDict`): the
    keywords it does not name go there, and the list ends with that dict }
  rest := nil;
  if (pk[n] = TK_CLASS) and (PRttiStr(NativeInt(pk[arity + n]))^ = 'pykw') then
  begin
    rest := TPyDict.Create;
    restv := rest;
    PXXObjRelease(Pointer(rest));
    for i := 0 to n - 1 do if i >= args.count then args.append(pynone);
  end;

  { positionals first, in the order written }
  nextPos := 0;
  for i := 0 to cnt - 1 do
    if pystr_of(kwNames.at(i)) = '' then
    begin
      if nextPos >= n then
      begin
        src.Free;
        EvalError('too many positional args to ' + mname);
      end;
      args.put(nextPos, src.at(i));
      seen[nextPos] := True;
      Inc(nextPos);
    end;

  { then every keyword, at the index its NAME declares }
  maxIdx := nextPos - 1;
  for i := 0 to cnt - 1 do
  begin
    nm := pystr_of(kwNames.at(i));
    if nm = '' then Continue;
    tgt := -1;
    { param p of the user-visible signature is Params[p+1]; Self is 0 }
    for p := 0 to n - 1 do
      if PyEqCI(PRttiStr(NativeInt(pk[arity + p + 1]))^, nm) then
      begin tgt := p; Break; end;
    { CPython's TypeErrors, word for word, and CATCHABLE: a call like this is
      only wrong when it runs, and a driver that spells one in a branch it never
      takes must run (st7789's `s.init(m, baudrate=..)` behind `try: s.MASTER`).
      This used to halt the process. The compiled-call twin is PyBindKwArgs. }
    if (rest <> nil) and ((tgt < 0) or (tgt = n - 1)) then
    begin
      rest.store(kwNames.at(i), src.at(i));
      Continue;
    end;
    if tgt < 0 then
    begin
      src.Free;
      raise TypeError.Create(mname + '() got an unexpected keyword argument '''
                             + nm + '''');
    end;
    if seen[tgt] then
    begin
      src.Free;
      raise TypeError.Create(mname + '() got multiple values for argument '''
                             + nm + '''');
    end;
    { `args` keeps its length through this whole permutation, so a target at or
      past it is precisely the GAP case — `put(chars=x)` on `put(index, chars)`
      wants slot 1 while slot 0 has no value. Caught HERE rather than by the
      completeness check below, because reaching that check would mean writing
      out of range first. }
    { The gap is closed from the CALLEE's own defaults when its signature
      record has them: the list grows to the keyword's slot, and the check
      below fills every slot nobody wrote. `.n(*xs, forced=9)` on a run-time
      dispatched call reaches here whenever a defaulted parameter sits between
      the star's last value and the keyword. }
    while (tgt >= args.count) and (pysig_default_slot(sig, args.count) <> nil) do
      args.append(PVariant(pysig_default_slot(sig, args.count))^);
    if tgt >= args.count then
    begin
      src.Free;
      EvalError('cannot bind ' + nm + '= in a call to ' + mname +
                ': it would leave an earlier parameter with no value, and this' +
                ' call shape can only omit TRAILING parameters');
    end;
    args.put(tgt, src.at(i));
    seen[tgt] := True;
    if tgt > maxIdx then maxIdx := tgt;
  end;
  src.Free;

  if rest <> nil then
  begin
    while args.count > n do args.pop;
    args.put(n - 1, restv);
    seen[n - 1] := True;
    maxIdx := n - 1;
  end;
  { every slot up to the highest one used must have a value: its own, or the
    callee's default }
  for p := 0 to maxIdx do
    if (not seen[p]) and (pysig_default_slot(sig, p) <> nil) then
    begin
      args.put(p, PVariant(pysig_default_slot(sig, p))^);
      seen[p] := True;
    end;
  for p := 0 to maxIdx do
    if not seen[p] then
      if sig <> nil then
        raise TypeError.Create(mname + '() missing a required argument (number ' +
                               pystr_of(Int64(p + 1)) + ')')
      else
      EvalError('cannot bind keyword args to ' + mname +
                ': parameter ' + pystr_of(Int64(p)) +
                ' has no value and this call shape cannot omit a middle one');
end;

{ The receiver's class name, for PyHostCall's messages only. It used to be
  copied into a local on every call, error or not. NamePtr can be nil, and a
  diagnostic that crashes while reporting a problem is worse than the problem. }
function PyHostClsName(cls: PClassRTTI): AnsiString;
begin
  if cls^.NamePtr <> nil then Result := cls^.NamePtr^ else Result := '<unnamed class>';
end;

{ Do all n parameters of a method take any value? }
function PyMethTakesAny(mi: PMethInfo; n: Integer): Boolean;
var pk: PInt64; i: Integer;
begin
  PyMethTakesAny := False;
  pk := PInt64(mi^.ParamKinds);
  if (pk = nil) and (n > 0) then Exit;
  for i := 1 to n do
    if pk[i] <> TK_VARIANT then Exit;
  PyMethTakesAny := True;
end;

{ The overload of a Pascal method that takes n arguments, the one for any value
  if it has that, or nil. }
function PyFindMethTaking(cls: PClassRTTI; const name: AnsiString; n: Integer): PMethInfo;
var meths: PMethInfo; i: Integer;
begin
  Result := nil;
  while cls <> nil do
  begin
    meths := cls^.MethsPtr;
    for i := 0 to Integer(cls^.MethCount) - 1 do
      if (Integer(meths[i].Arity) = n + 1) and PyNameEqAt(meths[i].NamePtr, name, True) then
      begin
        if Result = nil then Result := @meths[i];
        if PyMethTakesAny(@meths[i], n) then
        begin
          Result := @meths[i];
          Exit;
        end;
      end;
    if Result <> nil then Exit;
    cls := PClassRTTI(cls^.ParentRTTI);
  end;
end;

{ `Two.go`: the class named is the one that defines the method. }
function PyMethQualName(cls: PClassRTTI; const name: AnsiString; mi: PMethInfo): AnsiString;
var up: PClassRTTI;
begin
  up := PClassRTTI(cls^.ParentRTTI);
  while (up <> nil) and (PyFindMethCI(up, name) = mi) do
  begin
    cls := up;
    up := PClassRTTI(cls^.ParentRTTI);
  end;
  Result := PyHostClsName(cls) + '.' + name;
end;

{ A call no signature takes: CPython's TypeErrors, which count self. }
procedure PyRaiseSurplus(const qual: AnsiString; sig: Pointer; n, nargs: Integer);
var lo: Integer; m: AnsiString;
begin
  lo := n;
  while (lo > 0) and (pysig_default_slot(sig, lo - 1) <> nil) do Dec(lo);
  m := qual + '() takes ';
  if lo < n then m := m + 'from ' + pystr_of(Int64(lo + 1)) + ' to ';
  m := m + pystr_of(Int64(n + 1)) + ' positional argument';
  if n > 0 then m := m + 's';
  raise TypeError.Create(m + ' but ' + pystr_of(Int64(nargs + 1)) + ' were given');
end;

procedure PyRaiseMissing(const qual: AnsiString; mi: PMethInfo; sig: Pointer; n, nargs: Integer);
var i, k, left: Integer; pk: PInt64; m, names: AnsiString;
begin
  pk := PInt64(mi^.ParamKinds);
  k := 0;
  for i := nargs to n - 1 do
    if pysig_default_slot(sig, i) = nil then Inc(k);
  left := k;
  names := '';
  for i := nargs to n - 1 do
    if pysig_default_slot(sig, i) = nil then
    begin
      if left < k then
        if left > 1 then names := names + ', '
        else if k = 2 then names := names + ' and '
        else names := names + ', and ';
      names := names + Chr(39) + PRttiStr(NativeInt(pk[Integer(mi^.Arity) + i + 1]))^ + Chr(39);
      Dec(left);
    end;
  m := qual + '() missing ' + pystr_of(Int64(k)) + ' required positional argument';
  if k > 1 then m := m + 's';
  raise TypeError.Create(m + ': ' + names);
end;

{$ifdef PY_HOST_WORDS}
const PY_HOST_MAXW = 26;    { words behind self; 17 with a str or float result }
type TPyHostWords = array[0..PY_HOST_MAXW - 1] of NativeInt;

{ One 8-byte value as this target passes it. }
procedure PyHostPut64(v: Int64; var w: TPyHostWords; var nw: Integer; hidden: Boolean);
{$ifdef CPUXTENSA}var slot: Integer;{$endif}
begin
{$ifdef CPUXTENSA}
  { it starts at an even slot everywhere, registers and stack. Self is slot 0;
    the address of a Variant result comes before it in the windowed ABI, and
    in a register of its own under Call0. (Measured 2026-12-28, 27 shapes for
    each kind of result.) }
  slot := nw + 1;
{$ifdef PXX_XTENSA_WINDOWED}
  if hidden then Inc(slot);
{$endif}
  if Odd(slot) and (nw < PY_HOST_MAXW) then
  begin
    w[nw] := 0;
    Inc(nw);
  end;
{$endif}
{$ifdef CPURISCV32}
  { on the stack (self and seven words are in registers) it starts at an even
    slot: Rv32PadStackPair }
  if (nw >= 8) and (nw < PY_HOST_MAXW) and not Odd(nw) then
  begin
    w[nw] := 0;
    Inc(nw);
  end;
{$endif}
  if nw + 8 div SizeOf(Pointer) <= PY_HOST_MAXW then
  begin
{$ifdef PY_HOST_WORDS_HIFIRST}
    w[nw] := NativeInt(v shr 32);
    w[nw + 1] := NativeInt(v and $FFFFFFFF);
{$else}
    if SizeOf(Pointer) = 8 then w[nw] := NativeInt(v)
    else
    begin
      w[nw] := NativeInt(v and $FFFFFFFF);
      w[nw + 1] := NativeInt(v shr 32);
    end;
{$endif}
  end;
  Inc(nw, 8 div SizeOf(Pointer));
end;

function PyHostWordsI(code, self: Pointer; const w: TPyHostWords; nw: Integer): Int64;
begin
  case nw of
    0: Result := TPWI_0(code)(self);
    1: Result := TPWI_1(code)(self, w[0]);
    2: Result := TPWI_2(code)(self, w[0], w[1]);
    3: Result := TPWI_3(code)(self, w[0], w[1], w[2]);
    4: Result := TPWI_4(code)(self, w[0], w[1], w[2], w[3]);
    5: Result := TPWI_5(code)(self, w[0], w[1], w[2], w[3], w[4]);
    6: Result := TPWI_6(code)(self, w[0], w[1], w[2], w[3], w[4], w[5]);
    7: Result := TPWI_7(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6]);
    8: Result := TPWI_8(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
    9: Result := TPWI_9(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]);
    10: Result := TPWI_10(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9]);
    11: Result := TPWI_11(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10]);
    12: Result := TPWI_12(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    13: Result := TPWI_13(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12]);
    14: Result := TPWI_14(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13]);
    15: Result := TPWI_15(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14]);
    16: Result := TPWI_16(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
    17: Result := TPWI_17(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16]);
    18: Result := TPWI_18(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17]);
    19: Result := TPWI_19(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18]);
    20: Result := TPWI_20(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
    21: Result := TPWI_21(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20]);
    22: Result := TPWI_22(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21]);
    23: Result := TPWI_23(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22]);
    24: Result := TPWI_24(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23]);
    25: Result := TPWI_25(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24]);
    26: Result := TPWI_26(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24], w[25]);
  end;
end;

function PyHostWordsV(code, self: Pointer; const w: TPyHostWords; nw: Integer): Variant;
begin
  case nw of
    0: Result := TPWV_0(code)(self);
    1: Result := TPWV_1(code)(self, w[0]);
    2: Result := TPWV_2(code)(self, w[0], w[1]);
    3: Result := TPWV_3(code)(self, w[0], w[1], w[2]);
    4: Result := TPWV_4(code)(self, w[0], w[1], w[2], w[3]);
    5: Result := TPWV_5(code)(self, w[0], w[1], w[2], w[3], w[4]);
    6: Result := TPWV_6(code)(self, w[0], w[1], w[2], w[3], w[4], w[5]);
    7: Result := TPWV_7(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6]);
    8: Result := TPWV_8(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
    9: Result := TPWV_9(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]);
    10: Result := TPWV_10(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9]);
    11: Result := TPWV_11(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10]);
    12: Result := TPWV_12(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    13: Result := TPWV_13(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12]);
    14: Result := TPWV_14(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13]);
    15: Result := TPWV_15(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14]);
    16: Result := TPWV_16(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
    17: Result := TPWV_17(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16]);
    18: Result := TPWV_18(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17]);
    19: Result := TPWV_19(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18]);
    20: Result := TPWV_20(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
    21: Result := TPWV_21(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20]);
    22: Result := TPWV_22(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21]);
    23: Result := TPWV_23(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22]);
    24: Result := TPWV_24(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23]);
    25: Result := TPWV_25(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24]);
    26: Result := TPWV_26(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24], w[25]);
  end;
end;

function PyHostWordsS(code, self: Pointer; const w: TPyHostWords; nw: Integer): AnsiString;
begin
  case nw of
    0: Result := TPWS_0(code)(self);
    1: Result := TPWS_1(code)(self, w[0]);
    2: Result := TPWS_2(code)(self, w[0], w[1]);
    3: Result := TPWS_3(code)(self, w[0], w[1], w[2]);
    4: Result := TPWS_4(code)(self, w[0], w[1], w[2], w[3]);
    5: Result := TPWS_5(code)(self, w[0], w[1], w[2], w[3], w[4]);
    6: Result := TPWS_6(code)(self, w[0], w[1], w[2], w[3], w[4], w[5]);
    7: Result := TPWS_7(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6]);
    8: Result := TPWS_8(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
    9: Result := TPWS_9(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]);
    10: Result := TPWS_10(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9]);
    11: Result := TPWS_11(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10]);
    12: Result := TPWS_12(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    13: Result := TPWS_13(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12]);
    14: Result := TPWS_14(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13]);
    15: Result := TPWS_15(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14]);
    16: Result := TPWS_16(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
    17: Result := TPWS_17(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16]);
  end;
end;

function PyHostWordsD(code, self: Pointer; const w: TPyHostWords; nw: Integer): Double;
begin
  case nw of
    0: Result := TPWD_0(code)(self);
    1: Result := TPWD_1(code)(self, w[0]);
    2: Result := TPWD_2(code)(self, w[0], w[1]);
    3: Result := TPWD_3(code)(self, w[0], w[1], w[2]);
    4: Result := TPWD_4(code)(self, w[0], w[1], w[2], w[3]);
    5: Result := TPWD_5(code)(self, w[0], w[1], w[2], w[3], w[4]);
    6: Result := TPWD_6(code)(self, w[0], w[1], w[2], w[3], w[4], w[5]);
    7: Result := TPWD_7(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6]);
    8: Result := TPWD_8(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
    9: Result := TPWD_9(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]);
    10: Result := TPWD_10(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9]);
    11: Result := TPWD_11(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10]);
    12: Result := TPWD_12(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    13: Result := TPWD_13(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12]);
    14: Result := TPWD_14(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13]);
    15: Result := TPWD_15(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14]);
    16: Result := TPWD_16(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
    17: Result := TPWD_17(code)(self, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16]);
  end;
end;

{ Call the method mi of vmobj with the first nargs of its n parameters. }
procedure PyHostByWords(cls: PClassRTTI; mi: PMethInfo; const name: AnsiString; vmobj: Pointer;
                        args: TPyList; n, nargs: Integer; rk: Int64; owned: Boolean; var res: Variant);
var pk: PInt64; i, nw: Integer; kind, q: Int64; d: Double; a: Variant;
    w: TPyHostWords;
    { VARIANT args, whose ADDRESS is what travels. A raw record, deliberately not
      a Variant: a marshalling buffer, not an owner. `args` owns the value for
      the whole call }
    hold: array[0..PY_HOST_MAXW - 1] of TPyRec;
    texts: array of AnsiString;     { AnsiString-by-value args, kept alive across the call }
    why: AnsiString;
begin
  pk := PInt64(mi^.ParamKinds);
  nw := 0;
  for i := 1 to n do
  begin
    kind := TK_VARIANT;
    if pk <> nil then kind := pk[i];
    if (nw >= PY_HOST_MAXW) or not (kind in [1, 2, 3, 6, 13, 15, 17, 23, TK_VARIANT, TK_DOUBLE]) then
    begin
      why := ' is refused: its parameter shape is not one this bridge can pass (arity ' + pystr_of(Int64(n)) + '), kinds:';
      if pk <> nil then
        for nw := 1 to n do why := why + ' [param ' + pystr_of(Int64(nw)) + ' kind ' + pystr_of(pk[nw]) + ']';
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name + why);
    end;
    if i <= nargs then a := args.at(i - 1);
    if kind = TK_VARIANT then
    begin
      { an omitted one is a real None, not a nil address }
      hold[i - 1].VType := 0;
      hold[i - 1].Payload := 0;
      if i <= nargs then
      begin
        hold[i - 1].VType := PPyRec(@a)^.VType;       { RAW copy: no retain, }
        hold[i - 1].Payload := PPyRec(@a)^.Payload;   { and so no release }
      end;
      w[nw] := NativeInt(@hold[i - 1]);
      Inc(nw);
    end
    else if kind = TK_DOUBLE then
    begin
      d := 0;
      if i <= nargs then d := pyvar_to_float(a);
      Move(d, q, 8);
      PyHostPut64(q, w, nw, rk = TK_VARIANT);
    end
    else if kind = 13 then
    begin
      q := 0;
      if i <= nargs then q := pyvar_to_int(a);
      PyHostPut64(q, w, nw, rk = TK_VARIANT);
    end
    else
    begin
      w[nw] := 0;               { omitted -> per-kind zero default }
      if i > nargs then
      else if kind = 23 then
      begin
        if Length(texts) = 0 then SetLength(texts, n);
        texts[i - 1] := pystr_of(a);
        w[nw] := NativeInt(Pointer(texts[i - 1]));
      end
      else if (kind = 17) or (kind = 6) then
        { a Pointer/Callable/class param: a closure -> its object pointer, an
          object/function value -> its payload pointer, None -> nil }
        case PPyRec(@a)^.VType of
          VT_PYCLOSURE, 7: w[nw] := NativeInt(PPyRec(@a)^.Payload);
          0: ;
        else
          { a number or a str read as an object's address was a crash }
          if (kind = 6) and (PPyRec(@a)^.VType in [1, 2, 3, 4, 5, 6]) then
            raise TypeError.Create(PyHostClsName(cls) + '.' + name + '(): argument ' + pystr_of(Int64(i)) +
                                   ' must not be ''' + pytype_name_v(a) + '''');
          w[nw] := NativeInt(pyvar_to_int(a));
        end
      else if kind = 15 then w[nw] := pyidx_of(pyvar_as_int(a))       { an index }
      else w[nw] := NativeInt(pyvar_to_int(a));       { int/bool/char }
      Inc(nw);
    end;
  end;
  if (nw > PY_HOST_MAXW) or (nw > 17) and ((rk = 23) or (rk = TK_DOUBLE)) then
    raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name + ' is refused: arity '
            + pystr_of(Int64(n)) + ' is more than this bridge has thunks for');
  if rk = TK_VARIANT then res := PyHostWordsV(mi^.Code, vmobj, w, nw)
  else if rk = 23 then res := MakeStr(PyHostWordsS(mi^.Code, vmobj, w, nw))
  else if rk = TK_DOUBLE then res := MakeFloat(PyHostWordsD(mi^.Code, vmobj, w, nw))
  else
  begin
    q := PyNarrowRet(PyHostWordsI(mi^.Code, vmobj, w, nw), rk);   { the callee set only its own width }
    if (rk = 6) or (rk = 17) then
    begin
      PPyRec(@res)^.VType := 7;
      PPyRec(@res)^.Payload := q;
      if q = 0 then PPyRec(@res)^.VType := 0;      { a None in the slot of a class }
      if not owned then PXXObjRetain(Pointer(NativeInt(q)));      { slot owns +1 (magic-guarded) }
    end
    else if rk = 0 then res := MakeNone
    else if rk = 2 then res := pyvar_of_bool(q <> 0)
    else res := pyvar_of_int(q);
  end;
end;

{$else}
type
  { methods of 9 to 12 parameters, each of them a Variant and so an address }
  TPLongV_9 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9: NativeInt): Variant;
  TPLongV_10 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10: NativeInt): Variant;
  TPLongV_11 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11: NativeInt): Variant;
  TPLongV_12 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12: NativeInt): Variant;
  TPLongS_9 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9: NativeInt): AnsiString;
  TPLongS_10 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10: NativeInt): AnsiString;
  TPLongS_11 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11: NativeInt): AnsiString;
  TPLongS_12 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12: NativeInt): AnsiString;
  TPLongD_9 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9: NativeInt): Double;
  TPLongD_10 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10: NativeInt): Double;
  TPLongD_11 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11: NativeInt): Double;
  TPLongD_12 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12: NativeInt): Double;
  TPLongI_9 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9: NativeInt): Int64;
  TPLongI_10 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10: NativeInt): Int64;
  TPLongI_11 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11: NativeInt): Int64;
  TPLongI_12 = function(self: Pointer; p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12: NativeInt): Int64;

procedure PyHostCallLong(code, self: Pointer; args: TPyList; n: Integer; rk: Int64;
                         owned: Boolean; var res: Variant);
var a: array[0..11] of Variant; p: array[0..11] of NativeInt;
    i: Integer; v: Variant; t: AnsiString; d: Double; q: Int64;
begin
  q := 0; d := 0;
  for i := 0 to n - 1 do
  begin
    a[i] := args.at(i);
    p[i] := NativeInt(@a[i]);
  end;
  if rk = TK_VARIANT then
  begin
    case n of
      9: v := TPLongV_9(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
      10: v := TPLongV_10(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]);
      11: v := TPLongV_11(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10]);
      12: v := TPLongV_12(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]);
    end;
    res := v;
  end
  else if rk = 23 then
  begin
    case n of
      9: t := TPLongS_9(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
      10: t := TPLongS_10(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]);
      11: t := TPLongS_11(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10]);
      12: t := TPLongS_12(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]);
    end;
    res := MakeStr(t);
  end
  else if rk = TK_DOUBLE then
  begin
    case n of
      9: d := TPLongD_9(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
      10: d := TPLongD_10(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]);
      11: d := TPLongD_11(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10]);
      12: d := TPLongD_12(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]);
    end;
    res := MakeFloat(d);
  end
  else
  begin
    case n of
      9: q := TPLongI_9(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
      10: q := TPLongI_10(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]);
      11: q := TPLongI_11(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10]);
      12: q := TPLongI_12(code)(self, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]);
    end;
    if rk = 0 then res := MakeNone
    else if (rk = 6) or (rk = 17) then
    begin
      q := PyNarrowRet(q, rk);
      res := MakeNone;
      if q <> 0 then
      begin
        PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := q;
        if q = 0 then PPyRec(@res)^.VType := 0;      { a None in the slot of a class }
        if not owned then PXXObjRetain(Pointer(NativeInt(q)));
      end;
    end
    else if rk = 2 then res := pyvar_of_bool(PyNarrowRet(q, rk) <> 0)
    else res := pyvar_of_int(PyNarrowRet(q, rk));
  end;
end;

{$endif}
procedure PyHostCall(vmobj: Pointer; const name: AnsiString;
                     args: TPyList; kwNames: TPyList; var res: Variant);
var
  cls: PClassRTTI;
  mi:  PMethInfo;
  fpushfn: TFpushFn; fpopfn: TFpopFn;
  n, nargs: Integer;    { n = user args (Arity - 1) }
  pk: PInt64;
  allVariant: Boolean;
  i: Integer;
  rk: Int64;
  owned: Boolean;
{$ifndef PY_HOST_WORDS}
  a0, a1, a2, a3, a4, a5, a6, a7: Variant;
  code: Pointer;
  vf0: TVFn0; vf1: TVFn1; vf2: TVFn2; vf3: TVFn3; vf4: TVFn4; vf5: TVFn5; vf6: TVFn6; vf7: TVFn7; vf8: TVFn8;
  vp0: TVPr0; vp1: TVPr1; vp2: TVPr2; vp3: TVPr3; vp4: TVPr4; vp5: TVPr5; vp6: TVPr6; vp7: TVPr7; vp8: TVPr8;
  sf0: TSFn0; sf1: TSFn1; sf2: TSFn2; sf3: TSFn3; sf4: TSFn4; sf5: TSFn5;
  if0: TIFn0; if1: TIFn1; if2: TIFn2; if3: TIFn3; if4: TIFn4; if5: TIFn5;
  df0: TDFn0; df1: TDFn1; df2: TDFn2; df3: TDFn3; df4: TDFn4; df5: TDFn5;
  of0: TOFn0; of1: TOFn1; of2: TOFn2; of3: TOFn3; of4: TOFn4; of5: TOFn5;
  pf0: TPFn0; pf1: TPFn1; pf2: TPFn2; pf3: TPFn3; pf4: TPFn4; pf5: TPFn5;
  pvf0: TPVFn0; pvf1: TPVFn1; pvf2: TPVFn2; pvf3: TPVFn3; pvf4: TPVFn4; pvf5: TPVFn5;
  psf0: TPSFn0; psf1: TPSFn1; psf2: TPSFn2; psf3: TPSFn3; psf4: TPSFn4; psf5: TPSFn5;
  pmd_0_0: TPMD_0_0;
  pmv_0_1: TPMV_0_1;
  pms_0_1: TPMS_0_1;
  pmi_0_1: TPMI_0_1;
  pmd_0_1: TPMD_0_1;
  pmv_0_2: TPMV_0_2;
  pms_0_2: TPMS_0_2;
  pmi_0_2: TPMI_0_2;
  pmd_0_2: TPMD_0_2;
  pmv_0_3: TPMV_0_3;
  pms_0_3: TPMS_0_3;
  pmi_0_3: TPMI_0_3;
  pmd_0_3: TPMD_0_3;
  pmv_0_4: TPMV_0_4;
  pms_0_4: TPMS_0_4;
  pmi_0_4: TPMI_0_4;
  pmd_0_4: TPMD_0_4;
  pmv_0_5: TPMV_0_5;
  pms_0_5: TPMS_0_5;
  pmi_0_5: TPMI_0_5;
  pmd_0_5: TPMD_0_5;
  pmd_1_0: TPMD_1_0;
  pmv_1_1: TPMV_1_1;
  pms_1_1: TPMS_1_1;
  pmi_1_1: TPMI_1_1;
  pmd_1_1: TPMD_1_1;
  pmv_1_2: TPMV_1_2;
  pms_1_2: TPMS_1_2;
  pmi_1_2: TPMI_1_2;
  pmd_1_2: TPMD_1_2;
  pmv_1_3: TPMV_1_3;
  pms_1_3: TPMS_1_3;
  pmi_1_3: TPMI_1_3;
  pmd_1_3: TPMD_1_3;
  pmv_1_4: TPMV_1_4;
  pms_1_4: TPMS_1_4;
  pmi_1_4: TPMI_1_4;
  pmd_1_4: TPMD_1_4;
  pmd_2_0: TPMD_2_0;
  pmv_2_1: TPMV_2_1;
  pms_2_1: TPMS_2_1;
  pmi_2_1: TPMI_2_1;
  pmd_2_1: TPMD_2_1;
  pmv_2_2: TPMV_2_2;
  pms_2_2: TPMS_2_2;
  pmi_2_2: TPMI_2_2;
  pmd_2_2: TPMD_2_2;
  pmv_2_3: TPMV_2_3;
  pms_2_3: TPMS_2_3;
  pmi_2_3: TPMI_2_3;
  pmd_2_3: TPMD_2_3;
  pmd_3_0: TPMD_3_0;
  pmv_3_1: TPMV_3_1;
  pms_3_1: TPMS_3_1;
  pmi_3_1: TPMI_3_1;
  pmd_3_1: TPMD_3_1;
  pmv_3_2: TPMV_3_2;
  pms_3_2: TPMS_3_2;
  pmi_3_2: TPMI_3_2;
  pmd_3_2: TPMD_3_2;
  pmd_4_0: TPMD_4_0;
  pmv_4_1: TPMV_4_1;
  pms_4_1: TPMS_4_1;
  pmi_4_1: TPMI_4_1;
  pmd_4_1: TPMD_4_1;
  pmd_5_0: TPMD_5_0;
  pd: array[0..4] of Double; mc, kc: Integer; hasDouble, mixedInt: Boolean; dret: Double;
  ptrFamily: Boolean;
  pa: array[0..4] of Int64;
  psHold: array[0..4] of AnsiString;   { keep AnsiString-by-value args alive across the call }
  { VARIANT args, whose ADDRESS is what travels. A raw TPyRec, deliberately NOT
    a Variant: this is a marshalling BUFFER, not an owner. The value is owned by
    `args` for the whole call, and a managed Variant local here would release it
    a second time on the way out — the callee's own copy then dangled and the
    block came back as some list's element storage, so calling through it jumped
    into a variant array. `-dPXX_HEAP_DEBUG` says WRITE AFTER FREE. }
  pvHold: array[0..4] of TPyRec;
  pret: Int64;
  { The measured shape refusal below. sawDouble tracks whether a double has been
    seen yet while scanning the parameters left to right, which is all the order
    rule needs; shapeBad is empty for a shape this bridge passes correctly and
    otherwise says WHY, because "unsupported param shape" with no reason is what
    the older refusal here cost a bisect to read. }
  sawDouble: Boolean;
  shapeBad: AnsiString;
{$endif}
  sig: Pointer; other: PMethInfo;
begin
  cls := GetInstanceRTTI(vmobj);
  { INVARIANT, AND DELIBERATELY STILL A HALT. No RTTI means the compiler did not
    emit what this code requires: the program did nothing wrong, can do nothing
    about it, and there is no CPython exception this corresponds to. The sites
    below became raises because they report the PROGRAM's error; this one does
    not. }
  if cls = nil then begin writeln(StdErr, 'pyeval: no RTTI on vm for host call ', name); Halt(1); end;
  mi := PyFindMethCI(cls, name);
  { THE PROGRAM ASKED FOR A METHOD THAT IS NOT THERE, which is an AttributeError
    in CPython and was an uncatchable process exit here. Same wording as the
    attribute lookup in PyGetAttr, so the two read alike. }
  if mi = nil then
    raise AttributeError.Create(Chr(39) + PyHostClsName(cls) + Chr(39) +
      ' object has no attribute ' + Chr(39) + name + Chr(39));

  if (mi^.Flags and 4) <> 0 then vmobj := Pointer(cls);   { class-level: slot 0 is the class }
  n := Integer(mi^.Arity) - 1;   { drop Self }
  { `S.init`, as CPython names the callee in a call-shape TypeError }
  { The qualified name is only for its error messages, and building it was a
    concatenation on EVERY dynamic call; without keywords the binder returns
    before reading it. }
  sig := nil;
  if ((mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0) and (mi^.ParamKinds <> nil) then
    sig := Pointer(NativeInt(PInt64(mi^.ParamKinds)[2 * (n + 1)]));
  if (kwNames <> nil) or (args.count > n) or (args.count > PySigPosMax(sig)) then
    if PySigBind(sig, args, kwNames, n) then kwNames := nil;
  if kwNames <> nil then
  begin
    if cls^.NamePtr <> nil then
      PyBindHostKwArgs(args, kwNames, mi, n, cls^.NamePtr^ + '.' + name)
    else
      PyBindHostKwArgs(args, kwNames, mi, n, name);
  end;
  nargs := args.count;
  sig := nil;
  if (mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0 then
    sig := Pointer(NativeInt(PInt64(mi^.ParamKinds)[2 * (n + 1)]))
  else if (nargs <> n) or not PyMethTakesAny(mi, n) then
  begin
    other := PyFindMethTaking(cls, name, nargs);
    if other <> nil then begin mi := other; n := nargs; end;
  end;
  if nargs > n then PyRaiseSurplus(PyMethQualName(cls, name, mi), sig, n, nargs);
  pk := PInt64(mi^.ParamKinds);
  rk := mi^.RetKind;
  { an object result of a NilPy def arrives with its reference, a Pascal
    method's is borrowed (see PyUserObjNoArgMeth); the box takes one }
  owned := (rk = 6) and ((mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0);

  { THE CALLEE'S OWN DEFAULTS, filled from ITS signature rather than from
    whichever same-named method the frontend's candidate scan happened to see
    first.

    THIS IS THE HALF THAT MAKES OPEN-WORLD DISPATCH ACTUALLY OPEN. Until now a
    call deferred to run time could only be completed when the source wrote
    every parameter: the binder had mi^.Arity and no values, so
    `g.at(a, b)` against `at(self, x, z, outside=None)` raised a TypeError
    naming an argument the program is entitled to omit. Every caller that had
    to be right about a default was therefore the COMPILER, at a call site
    where the receiver's class is by definition not known -- which is the
    defect this is from.

    THE ROUTE IS THE NEW BLOCK WORD, NOT A NEW FIELD, so nothing about
    TMethInfo moves; see RTTI_METH_FLAG_HASSIG. The pointer is read only when
    the flag says the word is there AND the word is non-nil: a proc that got no
    signature record leaves it nil and this simply does not fire, which is the
    pre-existing behaviour.

    pysig_fill_defaults is ALL-OR-NOTHING. A partial fill would hand the body a
    slot the caller never wrote and the signature never settled, and calling at
    an arity the callee cannot take is the segfault this path exists to avoid.
    When it declines, the TypeError below still fires and still says the true
    thing. }
  if (nargs < n) and (pk <> nil) and ((mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0) then
  begin
    if pysig_fill_defaults(sig, args, n) then
      nargs := args.count
    else if (sig <> nil) and PySigBind(sig, args, nil, n) then   { its TypeError }
      nargs := args.count
    else if sig <> nil then
      PyRaiseMissing(PyMethQualName(cls, name, mi), mi, sig, n, nargs);
  end;

  { --- Double param/return shapes (fpush/fpop): the one non-Variant family --- }
  if (rk = 0) and (n = 1) and (pk <> nil) and (pk[1] = TK_DOUBLE) then
  begin
    fpushfn := TFpushFn(mi^.Code);
    fpushfn(vmobj, pyvar_to_float(args.at(0)));
    res := MakeNone;
    Exit;
  end;
  if (rk = TK_DOUBLE) and (n = 0) then
  begin
    fpopfn := TFpopFn(mi^.Code);
    res := MakeFloat(fpopfn(vmobj));
    Exit;
  end;

  { --- general family: every param is a Variant (true for a NilPy-compiled host,
        and for the typed push/pop shapes). Pass args by value (pxx passes each
        `const Variant` by address); box the result per RetKind. --- }
  allVariant := True;
  if pk <> nil then
    for i := 1 to n do
      if pk[i] <> TK_VARIANT then allVariant := False;

{$ifdef PY_HOST_WORDS}
  if allVariant and (nargs < n) then
    raise TypeError.Create(name + '() missing positional argument(s): its '
            + 'parameter list holds ' + pystr_of(Int64(n)) + ' and only '
            + pystr_of(Int64(nargs)) + ' could be bound');
  PyHostByWords(cls, mi, name, vmobj, args, n, nargs, rk, owned, res);
{$else}
  { --- pointer-family shape: an annotated host method whose params are all
        pointer-sized register values (int/int64/bool/char/pointer/class/
        AnsiString-by-value). uforth's `define_word(name: str, native: Callable,
        forth_body, immediate: bool) -> Word` is the driver. Each arg is coerced
        to the Int64 the callee's ABI expects in an integer register; omitted
        trailing params are filled from their per-kind zero default (None -> nil,
        False -> 0), matching Python's defaults. --- }
  if not allVariant then
  begin
    ptrFamily := (n <= 5) and (pk <> nil);
    hasDouble := False;
    if ptrFamily then
      for i := 1 to n do
        if pk[i] = TK_DOUBLE then hasDouble := True
        else if not ((pk[i] = 1) or (pk[i] = 2) or (pk[i] = 3) or (pk[i] = 13) or (pk[i] = 15) or
                (pk[i] = 17) or (pk[i] = 6) or (pk[i] = 23) or
                (pk[i] = TK_VARIANT)) then ptrFamily := False;
    if not ptrFamily then
    begin
      { Name the offending parameter. "unsupported param shape" on its own cost
        a bisect to turn into a sentence, and the shape is the whole question.
        NOW ONE STRING RATHER THAN A HEADER PLUS A LOOP OF WRITELNS: an exception
        carries a message, not a stream, and the kinds are the message. That is a
        gain and not just a translation -- the old form could be split across two
        streams, and was, until the diagnostics moved to stderr. }
      shapeBad := 'reflected call to ' + PyHostClsName(cls) + '.' + name + ' is refused: its '
                + 'parameter shape is not one this bridge can pass (arity '
                + pystr_of(Int64(n)) + '), kinds:';
      if pk <> nil then
        for i := 1 to n do
          shapeBad := shapeBad + ' [param ' + pystr_of(Int64(i)) + ' kind '
                    + pystr_of(pk[i]) + ']';
      raise TypeError.Create(shapeBad);
    end;

    { ---- SHAPES THIS BRIDGE GETS WRONG, refused instead of corrupted ----

      ONE DEFECT, TWO FACES. The thunk is chosen by `mc * 8 + kc` below -- the
      COUNT of integer-class arguments and the COUNT of doubles -- and called
      with every pa[] first and every pd[] second. So the thunk's parameter
      SEQUENCE is (ints..., doubles...) whatever the callee actually declared,
      and each pa[] slot is an Int64 whatever width the callee's parameter is.
      Both assumptions hold only for a subset of signatures:

        ORDER, every target, and it is POSITIONAL, not a property of "mixing".
          The thunk passes every pa[] slot and then every pd[] slot, so a callee
          whose doubles are all TRAILING already receives its arguments in the
          right places. What breaks is a double that comes BEFORE a non-double.
          `def fi(self, a, b)` narrowed to (Double, Int64), called reflectively
          with (9.5, 7), gave a=3.5e-323 (the int 7 read as a double) and
          b=4621537642612260864 (the bits of 9.5 read as an int) -- BYTE
          IDENTICAL on x86-64, aarch64, i386, arm32 and riscv32, which is what
          says this is logic here and not an ABI difference. So does (Double,
          Double, Int64) and, decisively, (Int64, Double, Int64): one double
          with a non-double after it is enough. With a pointer-sized parameter
          instead of the int it SIGSEGVs on x86-64 and aarch64. The comment on
          the TPM* types justifies the reordering with SysV's two independent
          register files; the callee is pxx-compiled Pascal and pxx's own
          convention does not classify that way, which is why the corruption is
          identical on all five.

          I FIRST WROTE THIS RULE AS "refuse any double mixed with a non-double"
          and that was WRONG -- it refuses (Int64, Double), (Int64, Double,
          Double) and (Int64, Int64, Double), all of which are CORRECT on all
          five targets. It was caught by the full test-nilpy tier turning
          test_nilpy_dynamic_call_takes_defaults_from_its_own_class red: that
          row's `at(self, x, z, outside)` has its double last, worked before the
          change, and agrees with CPython. My own test file could not have
          caught it, because both of its order rows put the double FIRST. One
          arrangement of a mix is not the mix.

        WIDTH, 32-bit only.  pa[] is `array of Int64`, so each argument occupies
          an 8-byte slot, while the callee reads its parameters at their own
          widths. On a 64-bit target every integer-class parameter is 8 bytes
          and the two agree. On a 32-bit one a pointer-sized parameter is 4, so
          everything after it shifts: (AnsiString, Int64) with ('T', 9) gave
          9 shl 32, and (Int64, AnsiString, AnsiString) lost the last string
          entirely. A TRAILING double does not escape this either -- it is
          read out of pd[], but the shifted pa[] is what decides how many slots
          were consumed: (AnsiString, Double) and (Variant, Double) both return
          the double as 0.0 on riscv32 and arm32, and (Variant, Variant, Double)
          SIGSEGVs on all three 32-bit targets. So the width rule applies to the
          NON-DOUBLE parameters and is independent of the order rule.

      MEASURED, not reasoned: 19 shapes across 6 targets, before and after, and
      the corrected rule was measured against the PRE-change compiler on each so
      that "refused" is only ever claimed for a shape that was already broken.
      See the LOGBOOK entry of 2026-09-28 and its 09-29 correction.

      THIS PATH ONLY. A method whose parameters are still Variants does not come
      here at all (`allVariant` above), so an unnarrowed host call is completely
      unaffected. What brings a method here is PyParamTypeFromSites narrowing a
      BARE parameter from its compiled call sites -- so, for the reflected
      caller, a compiled call site is what breaks it. The proper fix is a thunk
      per parameter-type SEQUENCE rather than per (m, k) counts, or a generic
      invoker; either is a design decision and neither is this. }
    shapeBad := '';

    { ORDER: a double may not precede a non-double. Equivalently, the parameter
      list must partition as [non-doubles...][doubles...], which is the shape
      the pa[]-then-pd[] call below actually produces. Trailing doubles are
      fine and common -- `at(self, x, z, outside)` is the ordinary case. }
    sawDouble := False;
    for i := 1 to n do
      if pk[i] = TK_DOUBLE then sawDouble := True
      else if sawDouble and (shapeBad = '') then
        shapeBad := 'parameter ' + pystr_of(Int64(i)) + ' (kind '
                  + pystr_of(pk[i]) + ') is not a double but follows one, and '
                  + 'this bridge passes every non-double before every double, '
                  + 'so they would arrive in the wrong order';

    { WIDTH, 32-bit only: every NON-DOUBLE parameter must be a full 64 bits, not
      merely every one but the last. A narrow last parameter looked safe and is
      not: nothing follows it to be displaced, so it survives on riscv32 --
      (Int64, AnsiString) and (Int64, Int64, AnsiString) both answer correctly
      there -- but i386 gets (Int64, AnsiString) WRONG (7 came back as
      34359738367) and arm32 gets (Int64, Int64, AnsiString) wrong while getting
      the two-parameter form right. Three 32-bit targets, three different
      boundaries, so the union is the only rule that is true everywhere and a
      per-target allow-list would rot.

      This deliberately refuses a few shapes that DO work on one 32-bit target:
      i386 handles (AnsiString, Double) and (Variant, Double), arm32 handles
      (Int64, AnsiString, Double). Each of those is wrong on at least one of the
      other two, and (Variant, Variant, Double) SIGSEGVs on all three. Refusing
      a working shape costs a caller a clear error; allowing a broken one costs
      a wrong answer, and on these targets often a crash. }
    if (shapeBad = '') and (SizeOf(Pointer) < 8) then
      for i := 1 to n do
        if (pk[i] <> TK_DOUBLE) and (shapeBad = '')
           and not ((pk[i] = 13) or (pk[i] = 14)) then
          shapeBad := 'parameter ' + pystr_of(Int64(i)) + ' (kind '
                    + pystr_of(pk[i]) + ') is not 64-bit, so the arguments would '
                    + 'be misaligned: a reflected call with pointer-sized '
                    + 'parameters is not supported on 32-bit targets yet';
    if shapeBad <> '' then
      raise TypeError.Create('reflected call to ' + name + ' is refused: '
              + shapeBad + '. This shape returned WRONG VALUES, or crashed, '
              + 'rather than failing before this check existed. Annotating the '
              + 'parameters does not help -- what narrowed them is the compiled '
              + 'call sites. Call it directly, or keep its parameters Variant, '
              + 'until the call bridge is fixed');

    for i := 0 to 4 do begin pa[i] := 0; pd[i] := 0.0; end;
    mc := 0; kc := 0;
    for i := 1 to n do
    begin
      if pk[i] = TK_DOUBLE then
      begin
        { the mixed family: a Double goes to the SSE file, in its own order }
        if (i - 1) < nargs then pd[kc] := pyvar_to_float(args.at(i - 1));
        Inc(kc);
      end
      else
      begin
      { A VARIANT param takes the ADDRESS of a 16-byte slot, which is what a
        `const Variant` parameter means at the ABI. pvHold owns the slot for the
        duration of the call — an `args.at()` temporary would not outlive the
        expression, and the callee reads through the pointer. Same reason
        psHold exists for an AnsiString.

        An OMITTED variant param is a real None (VT_EMPTY), NOT the zero the
        other kinds default to: zero would be a NULL address and the callee
        dereferences it unconditionally. `define_word("X", native=w)` omitting
        `forth_body` and `wid` is the everyday case. }
      if pk[i] = TK_VARIANT then
      begin
        if (i - 1) >= nargs then
        begin
          pvHold[mc].VType := 0;          { VT_EMPTY — a real None, see below }
          pvHold[mc].Payload := 0;
        end
        else
        begin
          a0 := args.at(i-1);
          pvHold[mc].VType := PPyRec(@a0)^.VType;      { RAW copy: no retain, }
          pvHold[mc].Payload := PPyRec(@a0)^.Payload;  { and so no release }
        end;
        pa[mc] := Int64(NativeInt(@pvHold[mc]));
      end
      else if (i - 1) >= nargs then
        pa[mc] := 0            { omitted -> per-kind zero default }
      else if pk[i] = 23 then
      begin
        psHold[mc] := pystr_of(args.at(i-1));
        pa[mc] := Int64(NativeInt(Pointer(psHold[mc])));
      end
      else if (pk[i] = 17) or (pk[i] = 6) then
      begin
        { a Pointer/Callable/class param: a closure -> its object pointer, an
          object/function value -> its payload pointer, None -> nil. }
        a0 := args.at(i-1);
        case PPyRec(@a0)^.VType of
          VT_PYCLOSURE: pa[mc] := PPyRec(@a0)^.Payload;
          7:            pa[mc] := PPyRec(@a0)^.Payload;
          0:            pa[mc] := 0;
        else
          { a number or a str read as an object's address was a crash }
          if (pk[i] = 6) and (PPyRec(@a0)^.VType in [1, 2, 3, 4, 5, 6]) then
            raise TypeError.Create(PyHostClsName(cls) + '.' + name + '(): argument ' + pystr_of(Int64(i)) +
                                   ' must not be ''' + pytype_name_v(a0) + '''');
          pa[mc] := pyvar_to_int(a0);
        end;
      end
      else if pk[i] = 15 then
        pa[mc] := pyidx_of(pyvar_as_int(args.at(i-1)))       { an index }
      else
        pa[mc] := pyvar_to_int(args.at(i-1));   { int/int64/bool/char }
      Inc(mc);
      end;
    end;
    code := mi^.Code;
    { --- the mixed family (see the TPM* types): m pointer-class args in
          pa[], k doubles in pd[], one thunk per (m, k, result) --- }
    if hasDouble or ((rk = TK_DOUBLE) and (n > 0)) then
    begin
      mixedInt := False; pret := 0;
      case mc * 8 + kc of
        0: begin
          if False then
          else if rk = TK_DOUBLE then begin pmd_0_0 := TPMD_0_0(code); dret := pmd_0_0(vmobj); res := MakeFloat(dret); end
          else Halt(1);   { unreachable: k = 0 arrives here only with a Double result }
        end;
        1: begin
          if rk = TK_VARIANT then begin pmv_0_1 := TPMV_0_1(code); res := pmv_0_1(vmobj, pd[0]); end
          else if rk = 23 then begin pms_0_1 := TPMS_0_1(code); res := MakeStr(pms_0_1(vmobj, pd[0])); end
          else if rk = TK_DOUBLE then begin pmd_0_1 := TPMD_0_1(code); dret := pmd_0_1(vmobj, pd[0]); res := MakeFloat(dret); end
          else begin pmi_0_1 := TPMI_0_1(code); pret := pmi_0_1(vmobj, pd[0]); mixedInt := True; end;
        end;
        2: begin
          if rk = TK_VARIANT then begin pmv_0_2 := TPMV_0_2(code); res := pmv_0_2(vmobj, pd[0], pd[1]); end
          else if rk = 23 then begin pms_0_2 := TPMS_0_2(code); res := MakeStr(pms_0_2(vmobj, pd[0], pd[1])); end
          else if rk = TK_DOUBLE then begin pmd_0_2 := TPMD_0_2(code); dret := pmd_0_2(vmobj, pd[0], pd[1]); res := MakeFloat(dret); end
          else begin pmi_0_2 := TPMI_0_2(code); pret := pmi_0_2(vmobj, pd[0], pd[1]); mixedInt := True; end;
        end;
        3: begin
          if rk = TK_VARIANT then begin pmv_0_3 := TPMV_0_3(code); res := pmv_0_3(vmobj, pd[0], pd[1], pd[2]); end
          else if rk = 23 then begin pms_0_3 := TPMS_0_3(code); res := MakeStr(pms_0_3(vmobj, pd[0], pd[1], pd[2])); end
          else if rk = TK_DOUBLE then begin pmd_0_3 := TPMD_0_3(code); dret := pmd_0_3(vmobj, pd[0], pd[1], pd[2]); res := MakeFloat(dret); end
          else begin pmi_0_3 := TPMI_0_3(code); pret := pmi_0_3(vmobj, pd[0], pd[1], pd[2]); mixedInt := True; end;
        end;
        4: begin
          if rk = TK_VARIANT then begin pmv_0_4 := TPMV_0_4(code); res := pmv_0_4(vmobj, pd[0], pd[1], pd[2], pd[3]); end
          else if rk = 23 then begin pms_0_4 := TPMS_0_4(code); res := MakeStr(pms_0_4(vmobj, pd[0], pd[1], pd[2], pd[3])); end
          else if rk = TK_DOUBLE then begin pmd_0_4 := TPMD_0_4(code); dret := pmd_0_4(vmobj, pd[0], pd[1], pd[2], pd[3]); res := MakeFloat(dret); end
          else begin pmi_0_4 := TPMI_0_4(code); pret := pmi_0_4(vmobj, pd[0], pd[1], pd[2], pd[3]); mixedInt := True; end;
        end;
        5: begin
          if rk = TK_VARIANT then begin pmv_0_5 := TPMV_0_5(code); res := pmv_0_5(vmobj, pd[0], pd[1], pd[2], pd[3], pd[4]); end
          else if rk = 23 then begin pms_0_5 := TPMS_0_5(code); res := MakeStr(pms_0_5(vmobj, pd[0], pd[1], pd[2], pd[3], pd[4])); end
          else if rk = TK_DOUBLE then begin pmd_0_5 := TPMD_0_5(code); dret := pmd_0_5(vmobj, pd[0], pd[1], pd[2], pd[3], pd[4]); res := MakeFloat(dret); end
          else begin pmi_0_5 := TPMI_0_5(code); pret := pmi_0_5(vmobj, pd[0], pd[1], pd[2], pd[3], pd[4]); mixedInt := True; end;
        end;
        8: begin
          if False then
          else if rk = TK_DOUBLE then begin pmd_1_0 := TPMD_1_0(code); dret := pmd_1_0(vmobj, pa[0]); res := MakeFloat(dret); end
          else Halt(1);   { unreachable: k = 0 arrives here only with a Double result }
        end;
        9: begin
          if rk = TK_VARIANT then begin pmv_1_1 := TPMV_1_1(code); res := pmv_1_1(vmobj, pa[0], pd[0]); end
          else if rk = 23 then begin pms_1_1 := TPMS_1_1(code); res := MakeStr(pms_1_1(vmobj, pa[0], pd[0])); end
          else if rk = TK_DOUBLE then begin pmd_1_1 := TPMD_1_1(code); dret := pmd_1_1(vmobj, pa[0], pd[0]); res := MakeFloat(dret); end
          else begin pmi_1_1 := TPMI_1_1(code); pret := pmi_1_1(vmobj, pa[0], pd[0]); mixedInt := True; end;
        end;
        10: begin
          if rk = TK_VARIANT then begin pmv_1_2 := TPMV_1_2(code); res := pmv_1_2(vmobj, pa[0], pd[0], pd[1]); end
          else if rk = 23 then begin pms_1_2 := TPMS_1_2(code); res := MakeStr(pms_1_2(vmobj, pa[0], pd[0], pd[1])); end
          else if rk = TK_DOUBLE then begin pmd_1_2 := TPMD_1_2(code); dret := pmd_1_2(vmobj, pa[0], pd[0], pd[1]); res := MakeFloat(dret); end
          else begin pmi_1_2 := TPMI_1_2(code); pret := pmi_1_2(vmobj, pa[0], pd[0], pd[1]); mixedInt := True; end;
        end;
        11: begin
          if rk = TK_VARIANT then begin pmv_1_3 := TPMV_1_3(code); res := pmv_1_3(vmobj, pa[0], pd[0], pd[1], pd[2]); end
          else if rk = 23 then begin pms_1_3 := TPMS_1_3(code); res := MakeStr(pms_1_3(vmobj, pa[0], pd[0], pd[1], pd[2])); end
          else if rk = TK_DOUBLE then begin pmd_1_3 := TPMD_1_3(code); dret := pmd_1_3(vmobj, pa[0], pd[0], pd[1], pd[2]); res := MakeFloat(dret); end
          else begin pmi_1_3 := TPMI_1_3(code); pret := pmi_1_3(vmobj, pa[0], pd[0], pd[1], pd[2]); mixedInt := True; end;
        end;
        12: begin
          if rk = TK_VARIANT then begin pmv_1_4 := TPMV_1_4(code); res := pmv_1_4(vmobj, pa[0], pd[0], pd[1], pd[2], pd[3]); end
          else if rk = 23 then begin pms_1_4 := TPMS_1_4(code); res := MakeStr(pms_1_4(vmobj, pa[0], pd[0], pd[1], pd[2], pd[3])); end
          else if rk = TK_DOUBLE then begin pmd_1_4 := TPMD_1_4(code); dret := pmd_1_4(vmobj, pa[0], pd[0], pd[1], pd[2], pd[3]); res := MakeFloat(dret); end
          else begin pmi_1_4 := TPMI_1_4(code); pret := pmi_1_4(vmobj, pa[0], pd[0], pd[1], pd[2], pd[3]); mixedInt := True; end;
        end;
        16: begin
          if False then
          else if rk = TK_DOUBLE then begin pmd_2_0 := TPMD_2_0(code); dret := pmd_2_0(vmobj, pa[0], pa[1]); res := MakeFloat(dret); end
          else Halt(1);   { unreachable: k = 0 arrives here only with a Double result }
        end;
        17: begin
          if rk = TK_VARIANT then begin pmv_2_1 := TPMV_2_1(code); res := pmv_2_1(vmobj, pa[0], pa[1], pd[0]); end
          else if rk = 23 then begin pms_2_1 := TPMS_2_1(code); res := MakeStr(pms_2_1(vmobj, pa[0], pa[1], pd[0])); end
          else if rk = TK_DOUBLE then begin pmd_2_1 := TPMD_2_1(code); dret := pmd_2_1(vmobj, pa[0], pa[1], pd[0]); res := MakeFloat(dret); end
          else begin pmi_2_1 := TPMI_2_1(code); pret := pmi_2_1(vmobj, pa[0], pa[1], pd[0]); mixedInt := True; end;
        end;
        18: begin
          if rk = TK_VARIANT then begin pmv_2_2 := TPMV_2_2(code); res := pmv_2_2(vmobj, pa[0], pa[1], pd[0], pd[1]); end
          else if rk = 23 then begin pms_2_2 := TPMS_2_2(code); res := MakeStr(pms_2_2(vmobj, pa[0], pa[1], pd[0], pd[1])); end
          else if rk = TK_DOUBLE then begin pmd_2_2 := TPMD_2_2(code); dret := pmd_2_2(vmobj, pa[0], pa[1], pd[0], pd[1]); res := MakeFloat(dret); end
          else begin pmi_2_2 := TPMI_2_2(code); pret := pmi_2_2(vmobj, pa[0], pa[1], pd[0], pd[1]); mixedInt := True; end;
        end;
        19: begin
          if rk = TK_VARIANT then begin pmv_2_3 := TPMV_2_3(code); res := pmv_2_3(vmobj, pa[0], pa[1], pd[0], pd[1], pd[2]); end
          else if rk = 23 then begin pms_2_3 := TPMS_2_3(code); res := MakeStr(pms_2_3(vmobj, pa[0], pa[1], pd[0], pd[1], pd[2])); end
          else if rk = TK_DOUBLE then begin pmd_2_3 := TPMD_2_3(code); dret := pmd_2_3(vmobj, pa[0], pa[1], pd[0], pd[1], pd[2]); res := MakeFloat(dret); end
          else begin pmi_2_3 := TPMI_2_3(code); pret := pmi_2_3(vmobj, pa[0], pa[1], pd[0], pd[1], pd[2]); mixedInt := True; end;
        end;
        24: begin
          if False then
          else if rk = TK_DOUBLE then begin pmd_3_0 := TPMD_3_0(code); dret := pmd_3_0(vmobj, pa[0], pa[1], pa[2]); res := MakeFloat(dret); end
          else Halt(1);   { unreachable: k = 0 arrives here only with a Double result }
        end;
        25: begin
          if rk = TK_VARIANT then begin pmv_3_1 := TPMV_3_1(code); res := pmv_3_1(vmobj, pa[0], pa[1], pa[2], pd[0]); end
          else if rk = 23 then begin pms_3_1 := TPMS_3_1(code); res := MakeStr(pms_3_1(vmobj, pa[0], pa[1], pa[2], pd[0])); end
          else if rk = TK_DOUBLE then begin pmd_3_1 := TPMD_3_1(code); dret := pmd_3_1(vmobj, pa[0], pa[1], pa[2], pd[0]); res := MakeFloat(dret); end
          else begin pmi_3_1 := TPMI_3_1(code); pret := pmi_3_1(vmobj, pa[0], pa[1], pa[2], pd[0]); mixedInt := True; end;
        end;
        26: begin
          if rk = TK_VARIANT then begin pmv_3_2 := TPMV_3_2(code); res := pmv_3_2(vmobj, pa[0], pa[1], pa[2], pd[0], pd[1]); end
          else if rk = 23 then begin pms_3_2 := TPMS_3_2(code); res := MakeStr(pms_3_2(vmobj, pa[0], pa[1], pa[2], pd[0], pd[1])); end
          else if rk = TK_DOUBLE then begin pmd_3_2 := TPMD_3_2(code); dret := pmd_3_2(vmobj, pa[0], pa[1], pa[2], pd[0], pd[1]); res := MakeFloat(dret); end
          else begin pmi_3_2 := TPMI_3_2(code); pret := pmi_3_2(vmobj, pa[0], pa[1], pa[2], pd[0], pd[1]); mixedInt := True; end;
        end;
        32: begin
          if False then
          else if rk = TK_DOUBLE then begin pmd_4_0 := TPMD_4_0(code); dret := pmd_4_0(vmobj, pa[0], pa[1], pa[2], pa[3]); res := MakeFloat(dret); end
          else Halt(1);   { unreachable: k = 0 arrives here only with a Double result }
        end;
        33: begin
          if rk = TK_VARIANT then begin pmv_4_1 := TPMV_4_1(code); res := pmv_4_1(vmobj, pa[0], pa[1], pa[2], pa[3], pd[0]); end
          else if rk = 23 then begin pms_4_1 := TPMS_4_1(code); res := MakeStr(pms_4_1(vmobj, pa[0], pa[1], pa[2], pa[3], pd[0])); end
          else if rk = TK_DOUBLE then begin pmd_4_1 := TPMD_4_1(code); dret := pmd_4_1(vmobj, pa[0], pa[1], pa[2], pa[3], pd[0]); res := MakeFloat(dret); end
          else begin pmi_4_1 := TPMI_4_1(code); pret := pmi_4_1(vmobj, pa[0], pa[1], pa[2], pa[3], pd[0]); mixedInt := True; end;
        end;
        40: begin
          if False then
          else if rk = TK_DOUBLE then begin pmd_5_0 := TPMD_5_0(code); dret := pmd_5_0(vmobj, pa[0], pa[1], pa[2], pa[3], pa[4]); res := MakeFloat(dret); end
          else Halt(1);   { unreachable: k = 0 arrives here only with a Double result }
        end;
      else
        raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
                + ' is refused: this bridge has no thunk for a mixed shape of '
                + pystr_of(Int64(mc)) + ' integer-class and ' + pystr_of(Int64(kc))
                + ' double parameters');
      end;
      if mixedInt then
      begin
        pret := PyNarrowRet(pret, rk);
        if (rk = 6) or (rk = 17) then
        begin
          PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := pret;
          if pret = 0 then PPyRec(@res)^.VType := 0;      { a None in the slot of a class }
          if not owned then PXXObjRetain(Pointer(NativeInt(pret)));
        end
        else if rk = 0 then res := MakeNone
        else if rk = 2 then res := pyvar_of_bool(pret <> 0)   { a Boolean shares the register, not the Python type }
        else res := pyvar_of_int(pret);
      end;
      Exit;
    end;
    { The RESULT decides the thunk, the arguments never do — they are all one
      register wide by now. A Variant result comes back through the hidden
      destination and an AnsiString is managed, so neither can be read out of
      the Int64 thunk: `pyvar_of_int` on a string handle used to hand the caller
      an INTEGER, silently. }
    if rk = TK_VARIANT then
    begin
      case n of
        0: begin pvf0 := TPVFn0(code); res := pvf0(vmobj); end;
        1: begin pvf1 := TPVFn1(code); res := pvf1(vmobj, pa[0]); end;
        2: begin pvf2 := TPVFn2(code); res := pvf2(vmobj, pa[0], pa[1]); end;
        3: begin pvf3 := TPVFn3(code); res := pvf3(vmobj, pa[0], pa[1], pa[2]); end;
        4: begin pvf4 := TPVFn4(code); res := pvf4(vmobj, pa[0], pa[1], pa[2], pa[3]); end;
        5: begin pvf5 := TPVFn5(code); res := pvf5(vmobj, pa[0], pa[1], pa[2], pa[3], pa[4]); end;
      end;
      Exit;
    end;
    if rk = 23 then
    begin
      case n of
        0: begin psf0 := TPSFn0(code); res := MakeStr(psf0(vmobj)); end;
        1: begin psf1 := TPSFn1(code); res := MakeStr(psf1(vmobj, pa[0])); end;
        2: begin psf2 := TPSFn2(code); res := MakeStr(psf2(vmobj, pa[0], pa[1])); end;
        3: begin psf3 := TPSFn3(code); res := MakeStr(psf3(vmobj, pa[0], pa[1], pa[2])); end;
        4: begin psf4 := TPSFn4(code); res := MakeStr(psf4(vmobj, pa[0], pa[1], pa[2], pa[3])); end;
        5: begin psf5 := TPSFn5(code); res := MakeStr(psf5(vmobj, pa[0], pa[1], pa[2], pa[3], pa[4])); end;
      end;
      Exit;
    end;
    case n of
      0: begin pf0 := TPFn0(code); pret := pf0(vmobj); end;
      1: begin pf1 := TPFn1(code); pret := pf1(vmobj, pa[0]); end;
      2: begin pf2 := TPFn2(code); pret := pf2(vmobj, pa[0], pa[1]); end;
      3: begin pf3 := TPFn3(code); pret := pf3(vmobj, pa[0], pa[1], pa[2]); end;
      4: begin pf4 := TPFn4(code); pret := pf4(vmobj, pa[0], pa[1], pa[2], pa[3]); end;
      5: begin pf5 := TPFn5(code); pret := pf5(vmobj, pa[0], pa[1], pa[2], pa[3], pa[4]); end;
    end;
    pret := PyNarrowRet(pret, rk);   { the callee set only its own width }
    { box the result by its kind: class/pointer -> VT_OBJECT; ordinal -> int;
      void (rk=0) -> None. }
    if (rk = 6) or (rk = 17) then
    begin
      PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := pret;
      if pret = 0 then PPyRec(@res)^.VType := 0;      { a None in the slot of a class }
      if not owned then PXXObjRetain(Pointer(NativeInt(pret)));   { slot owns +1 (magic-guarded) }
    end
    else if rk = 0 then res := MakeNone
    else if rk = 2 then res := pyvar_of_bool(pret <> 0)
    { A BOOLEAN return through the pointer family: `contains(self, x, z)`
      with both parameters typed Int64 from their call sites (4e2507c6b) left
      the all-variant arm below, whose re-box by kind this arm never had, and
      printed 1 where CPython prints True (test_nilpy_open_world_method_dispatch,
      2026-09-16). Same rule as the register family's, in its third home. }
    else res := pyvar_of_int(pret);
    Exit;
  end;
  { TOO FEW ARGUMENTS IS THE PROGRAM'S ERROR, SO IT IS THE PROGRAM'S EXCEPTION.
    This was `writeln` + `Halt(1)` until 2026-09-11: an uncatchable process exit,
    on stdout, with no traceback and no line number, where CPython raises a
    TypeError a program can catch. It was always reachable -- every call the
    open-world NAME fall-through defers lands here -- and the arity fall-through
    added the same day (bug-n-a-method-call-is-refused-on-arity-from-the-
    candidates-compiled-so-far-so-import-order-decides) deliberately routes a
    class of calls here that used to be refused at COMPILE time. That trade is
    right, and it makes this path's failure mode this frontend's problem rather
    than an edge of it.
    Every caller of PyHostCall is in this unit (five, checked), and a Halt is
    unrecoverable, so nothing could have been relying on it to return.
    THE COUNT IS DELIBERATELY NOT CALLED 'REQUIRED'. CPython says `analyze()
    missing 1 required positional argument: 'fn'`; all this path knows is
    mi^.Arity, which counts DEFAULTED parameters too, so the same call would
    have it say 2. Defaults ARE already bound by the time this runs (measured:
    `d.zqx(1)` against `zqx(self, a, b=5)` answers 6 here and in CPython), so
    the gap is real -- it is the NUMBER that would be a false statement, and a
    diagnostic that over-counts is the same defect as one that under-reports.
    bug-n-a-too-few-args-runtime-dispatch-halts-the-process-where-cpython-raises-typeerror }
  if nargs < n then
    raise TypeError.Create(name + '() missing positional argument(s): its '
            + 'parameter list holds ' + pystr_of(Int64(n)) + ' and only '
            + pystr_of(Int64(nargs)) + ' could be bound');

  if (n > 8) and (n <= 12) then
  begin
    PyHostCallLong(mi^.Code, vmobj, args, n, rk, owned, res);
    Exit;
  end;

  if n >= 1 then a0 := args.at(0);
  if n >= 2 then a1 := args.at(1);
  if n >= 3 then a2 := args.at(2);
  if n >= 4 then a3 := args.at(3);
  if n >= 5 then a4 := args.at(4);
  if n >= 6 then a5 := args.at(5);
  if n >= 7 then a6 := args.at(6);
  if n >= 8 then a7 := args.at(7);
  code := mi^.Code;

  { Variant return }
  if rk = TK_VARIANT then
  begin
    case n of
      0: begin vf0 := TVFn0(code); res := vf0(vmobj); end;
      1: begin vf1 := TVFn1(code); res := vf1(vmobj, a0); end;
      2: begin vf2 := TVFn2(code); res := vf2(vmobj, a0, a1); end;
      3: begin vf3 := TVFn3(code); res := vf3(vmobj, a0, a1, a2); end;
      4: begin vf4 := TVFn4(code); res := vf4(vmobj, a0, a1, a2, a3); end;
      5: begin vf5 := TVFn5(code); res := vf5(vmobj, a0, a1, a2, a3, a4); end;
      6: begin vf6 := TVFn6(code); res := vf6(vmobj, a0, a1, a2, a3, a4, a5); end;
      7: begin vf7 := TVFn7(code); res := vf7(vmobj, a0, a1, a2, a3, a4, a5, a6); end;
      8: begin vf8 := TVFn8(code); res := vf8(vmobj, a0, a1, a2, a3, a4, a5, a6, a7); end;
    else
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
              + ' is refused: arity ' + pystr_of(Int64(n)) + ' is more than this '
              + 'bridge has thunks for');
    end;
    Exit;
  end;

  { void return }
  if rk = 0 then
  begin
    case n of
      0: begin vp0 := TVPr0(code); vp0(vmobj); end;
      1: begin vp1 := TVPr1(code); vp1(vmobj, a0); end;
      2: begin vp2 := TVPr2(code); vp2(vmobj, a0, a1); end;
      3: begin vp3 := TVPr3(code); vp3(vmobj, a0, a1, a2); end;
      4: begin vp4 := TVPr4(code); vp4(vmobj, a0, a1, a2, a3); end;
      5: begin vp5 := TVPr5(code); vp5(vmobj, a0, a1, a2, a3, a4); end;
      6: begin vp6 := TVPr6(code); vp6(vmobj, a0, a1, a2, a3, a4, a5); end;
      7: begin vp7 := TVPr7(code); vp7(vmobj, a0, a1, a2, a3, a4, a5, a6); end;
      8: begin vp8 := TVPr8(code); vp8(vmobj, a0, a1, a2, a3, a4, a5, a6, a7); end;
    else
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
              + ' is refused: arity ' + pystr_of(Int64(n)) + ' is more than this '
              + 'bridge has thunks for');
    end;
    res := MakeNone;
    Exit;
  end;

  { AnsiString return (next_token_strict, next_token, …) — arity 0..5 }
  if rk = 23 then
  begin
    case n of
      0: begin sf0 := TSFn0(code); res := MakeStr(sf0(vmobj)); end;
      1: begin sf1 := TSFn1(code); res := MakeStr(sf1(vmobj, a0)); end;
      2: begin sf2 := TSFn2(code); res := MakeStr(sf2(vmobj, a0, a1)); end;
      3: begin sf3 := TSFn3(code); res := MakeStr(sf3(vmobj, a0, a1, a2)); end;
      4: begin sf4 := TSFn4(code); res := MakeStr(sf4(vmobj, a0, a1, a2, a3)); end;
      5: begin sf5 := TSFn5(code); res := MakeStr(sf5(vmobj, a0, a1, a2, a3, a4)); end;
    else
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
              + ' is refused: arity ' + pystr_of(Int64(n)) + ' is more than this '
              + 'bridge has thunks for');
    end;
    Exit;
  end;

  { Int64 / Integer / Boolean / Char return — arity 0..5.

    An implicitly-returning NilPy method lands HERE, not in the void arm: a def
    with no `return` is typed Integer, which is why an ordinary
    `def put(self, a, b, c)` was refused as "int-return arity 3" even though it
    returns nothing. That typing is its own, separately tracked gap
    (feature-nilpy-none-variant); what this arm owes it is the arity. }
  if (rk = 13) or (rk = 1) or (rk = 2) or (rk = 3) then
  begin
    case n of
      0: begin if0 := TIFn0(code); res := pyvar_of_int(PyNarrowRet(if0(vmobj), rk)); end;
      1: begin if1 := TIFn1(code); res := pyvar_of_int(PyNarrowRet(if1(vmobj, a0), rk)); end;
      2: begin if2 := TIFn2(code); res := pyvar_of_int(PyNarrowRet(if2(vmobj, a0, a1), rk)); end;
      3: begin if3 := TIFn3(code); res := pyvar_of_int(PyNarrowRet(if3(vmobj, a0, a1, a2), rk)); end;
      4: begin if4 := TIFn4(code); res := pyvar_of_int(PyNarrowRet(if4(vmobj, a0, a1, a2, a3), rk)); end;
      5: begin if5 := TIFn5(code); res := pyvar_of_int(PyNarrowRet(if5(vmobj, a0, a1, a2, a3, a4), rk)); end;
    else
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
              + ' is refused: arity ' + pystr_of(Int64(n)) + ' is more than this '
              + 'bridge has thunks for');
    end;
    { (PyNarrowRet: the callee set only its own width -- see pylib.) }
    { A BOOLEAN return shares this family's ABI but not its Python type: boxed
      as an int it printed `1` where CPython prints `True`. Re-boxed by the
      declared kind after the call, so the one register-shaped family still
      serves all four kinds. }
    if rk = 2 then res := pyvar_of_bool(pyvar_to_int(res) <> 0);
    Exit;
  end;

  { Double / Single return — arity 0..5. No arm at all before this: a host
    method answering a float died on "unsupported host-call return kind". }
  if (rk = 19) or (rk = 18) then
  begin
    case n of
      0: begin df0 := TDFn0(code); res := df0(vmobj); end;
      1: begin df1 := TDFn1(code); res := df1(vmobj, a0); end;
      2: begin df2 := TDFn2(code); res := df2(vmobj, a0, a1); end;
      3: begin df3 := TDFn3(code); res := df3(vmobj, a0, a1, a2); end;
      4: begin df4 := TDFn4(code); res := df4(vmobj, a0, a1, a2, a3); end;
      5: begin df5 := TDFn5(code); res := df5(vmobj, a0, a1, a2, a3, a4); end;
    else
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
              + ' is refused: arity ' + pystr_of(Int64(n)) + ' is more than this '
              + 'bridge has thunks for');
    end;
    Exit;
  end;

  { CLASS / pointer return — arity 0..5, boxed as VT_OBJECT with the slot taking
    its own reference, exactly as the no-argument fast path above does. This is
    what lets a reflected call hand back an object the next call can reach. }
  if (rk = 6) or (rk = 17) then
  begin
    pret := nil;
    case n of
      0: begin of0 := TOFn0(code); pret := of0(vmobj); end;
      1: begin of1 := TOFn1(code); pret := of1(vmobj, a0); end;
      2: begin of2 := TOFn2(code); pret := of2(vmobj, a0, a1); end;
      3: begin of3 := TOFn3(code); pret := of3(vmobj, a0, a1, a2); end;
      4: begin of4 := TOFn4(code); pret := of4(vmobj, a0, a1, a2, a3); end;
      5: begin of5 := TOFn5(code); pret := of5(vmobj, a0, a1, a2, a3, a4); end;
    else
      raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
              + ' is refused: arity ' + pystr_of(Int64(n)) + ' is more than this '
              + 'bridge has thunks for');
    end;
    PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := pret;
    if pret = 0 then PPyRec(@res)^.VType := 0;      { a None in the slot of a class }
    if not owned then PXXObjRetain(Pointer(NativeInt(pret)));
    Exit;
  end;

  raise TypeError.Create('reflected call to ' + PyHostClsName(cls) + '.' + name
          + ' is refused: this bridge cannot box a return value of kind '
          + pystr_of(Int64(rk)));
{$endif}
end;

{ ---- field (attribute) reflection: M2 ---- }

{ Read field `name` on `obj` and box it by its TTypeKind. Scalar kinds unbox to
  int/bool/float; a string field to a str variant; anything else (a class-valued
  field like memory/stack) is boxed as VT_OBJECT holding the field's stored
  pointer, so a following subscript / method call can reach it. }
procedure PyFieldGet(obj: Pointer; const name: AnsiString; var res: Variant);
var
  cls: PClassRTTI;
  kind: Int64;
  p: Pointer;
  r: PPyRec;
  mi: PMethInfo;
  noArgs: TPyList;
  gname: AnsiString;
begin
  cls := GetInstanceRTTI(obj);
  if cls = nil then begin writeln(StdErr, 'pyeval: no RTTI for attribute ', name); Halt(1); end;
  p := PyFieldPtrCached(obj, cls, name, kind);
  if p = nil then
  begin
    { A @property compiles to a METHOD, so an attribute read that misses the
      fields must invoke a 0-arg method of that name (uforth's `vm.base` — a
      miss here read the dynattr store instead, yielded None, and `ud % base`
      divided by zero). Arity 1 = self only, the getter shape; anything wider
      is a real method and stays a plain (dynattr) miss so `vm.push` as a
      value is not suddenly a call. }
    gname := '__prop_get_' + name;      { the @property getter's mangled name }
    mi := PyFindMethCI(cls, gname);
    if mi = nil then
    begin
      gname := name;
      mi := PyFindMethCI(cls, name);
    end;
    if (mi <> nil) and (mi^.Arity = 1) then
    begin
      noArgs := TPyList.Create;
      PyHostCall(obj, gname, noArgs, TPyList(nil), res);
      noArgs.Free;
      Exit;
    end;
    res := pydynattr_get(obj, name);
    Exit;
  end;
  r := PPyRec(@res);
  case kind of
    1: res := pyvar_of_int(PLongInt(p)^);        { tyInteger — 4-byte }
    2: res := pyvar_of_bool(PByte(p)^ <> 0);     { tyBoolean }
    3: res := pyvar_of_int(PByte(p)^);           { tyChar }
    13: res := pyvar_of_int(PInt64(p)^);         { tyInt64 }
    18: res := MakeFloat(PSingle(p)^);           { tySingle }
    19: res := MakeFloat(PDouble(p)^);           { tyDouble }
    22: res := PVariant(p)^;                      { tyVariant — copy the slot }
    23: res := MakeStr(PAnsiString(p)^);          { tyAnsiString (deref arg owned by the isNilPy arg lowering) }
    { tyPromoInt32 / tyPromoInt64 — a promotable int is an AGGREGATE
      ({tag, payload}, two machine words), so without these two arms it fell to
      the else below and was read as an OBJECT POINTER: VType 7 with the promo
      TAG as the payload, plus a PXXObjRetain on that number. The value then
      travelled as a plausible object until something asked it for a number,
      which is how `SLICE = 2 << 20` at class level surfaced four frames away as
      `TypeError: expected a number, got object` inside an interpreted lambda —
      and why the retain on a tag-shaped address could fault instead.
      A class attribute whose initialiser is an arithmetic EXPRESSION is typed
      tyPromoInt64 by the class-attribute retype, so this is the ordinary shape,
      not an exotic one; a single literal stays tyInt64 and took arm 13, which is
      why only the expression spelling was ever wrong.
      bug-n-a-promotable-int-field-is-boxed-as-an-object }
    27, 28: PXXPromoToVariant(@res, p);
  else
    { class / aggregate field: the slot holds an object pointer; expose it as a
      VT_OBJECT so subscripts and method calls can reach the container. A field
      read BORROWS — the field keeps its own ref — so the variant must take +1
      (no-op on unheadered Pascal instances; the variant's scope-exit release
      balances it once the object arms are live). }
    r^.VType := 7; r^.Payload := PInt64(p)^;
    if r^.Payload = 0 then r^.VType := 0;
    PXXObjRetain(Pointer(NativeInt(r^.Payload)));
  end;
end;

{ Write `val` into scalar/string field `name` on `obj`, coercing to the field's
  kind. Object-typed fields are not writable this way in M2 (would need lifetime
  handling); rejected. }
procedure PyFieldSet(obj: Pointer; const name: AnsiString; const val: Variant);
var
  cls: PClassRTTI;
  kind: Int64;
  p: Pointer;
begin
  cls := GetInstanceRTTI(obj);
  if cls = nil then begin writeln(StdErr, 'pyeval: no RTTI for attribute ', name); Halt(1); end;
  p := PyFieldPtrCached(obj, cls, name, kind);
  if p = nil then begin pydynattr_set(obj, name, val); Exit; end;
  case kind of
    1: PLongInt(p)^ := pyvar_to_int(val);
    2: if pyvar_to_bool(val) then PByte(p)^ := 1 else PByte(p)^ := 0;
    3: PByte(p)^ := pyvar_to_int(val) and $FF;
    13: PInt64(p)^ := pyvar_to_int(val);
    18: PSingle(p)^ := pyvar_to_float(val);
    19: PDouble(p)^ := pyvar_to_float(val);
    22: PVariant(p)^ := val;
    23: PAnsiString(p)^ := pystr_of(val);
  else
    { The program assigned to an attribute whose stored type this reflection cannot
      write. CPython assigns it happily, so a refusal is the honest report and a
      process exit was not one. No class name here: PyFieldSet takes a bare obj. }
    raise TypeError.Create('cannot assign to attribute ' + Chr(39) + name + Chr(39)
            + ': its declared type is not one this reflection can write');
  end;
end;

{ container[index] read. `container` is a VT_OBJECT variant; a list yields the
  element (Python negative indexing), a bytes object an int, a dict the value at
  the key. Slices are not handled here (M2b). }
procedure PySubscriptGet(const container: Variant; const index: Variant;
                         var res: Variant);
var o: TObject; li: TPyList; by: TPyBytes; di: TPyDict; i, n: Int64;
    s: AnsiString;
begin
  if PPyRec(@container)^.VType = 6 then
  begin
    { s[i] — a one-character string, Python indexing (the pictured-numeric
      digit table `'0123456789...'[digit]` comes through here) }
    s := PPyAnsiString(@PPyRec(@container)^.Payload)^;
    n := Length(s); i := pyvar_to_int(index);
    if i < 0 then i := i + n;
    if (i < 0) or (i >= n) then
    raise IndexError.Create('string index out of range');
    res := MakeStr(s[i + 1]);
    Exit;
  end;
  if PPyRec(@container)^.VType <> 7 then
  raise TypeError.Create(Chr(39) + PyVarTypeNameOf(container) + Chr(39) +
                           ' object is not subscriptable');
  o := TObject(Pointer(PPyRec(@container)^.Payload));
  if o is TPyList then
  begin
    li := TPyList(o); n := li.count; i := pyvar_to_int(index);
    if i < 0 then i := i + n;
    if (i < 0) or (i >= n) then raise IndexError.Create('list index out of range');
    res := li.at(i);
  end
  else if o is TPyBytes then
  begin
    by := TPyBytes(o); n := by.count; i := pyvar_to_int(index);
    if i < 0 then i := i + n;
    if (i < 0) or (i >= n) then raise IndexError.Create('index out of range');
    res := pyvar_of_int(by.at(i));
  end
  else if o is TPyDict then
  begin
    di := TPyDict(o);
    res := di.fetch(index);
  end
  else
    raise TypeError.Create(Chr(39) + pytype_name_v(container) + Chr(39) +
         ' object is not subscriptable');
end;

{ container[index] = val }
procedure PySubscriptSet(const container: Variant; const index: Variant;
                         const val: Variant);
var o: TObject; li: TPyList; by: TPyBytes; di: TPyDict; i, n: Int64;
begin
  if PPyRec(@container)^.VType <> 7 then
  raise TypeError.Create(Chr(39) + PyVarTypeNameOf(container) + Chr(39) +
                           ' object does not support item assignment');
  o := TObject(Pointer(PPyRec(@container)^.Payload));
  if o is TPyList then
  begin
    li := TPyList(o); n := li.count; i := pyvar_to_int(index);
    if i < 0 then i := i + n;
    if (i < 0) or (i >= n) then
      raise IndexError.Create('list assignment index out of range');
    li.put(i, val);
  end
  { DELEGATED, and it used to be hand-rolled: TPyBytes.put already applies the
    negative-index rule, raises `bytearray index out of range` -- with the type
    name CPython prints, which the local message omitted -- and rejects a value
    outside 0..255 with CPython's ValueError. The local copy masked with $FF
    instead, so `exec("b[0] = 256", d, d)` stored 0 and printed nothing, where
    CPython raises. Measured before the change: `[0]` against a ValueError.
    pylib's pyvar_setitem grew the same arm the same way, so the three write
    paths (a static receiver, a variant receiver, the interpreter) are now one
    mechanism rather than three copies of one rule. }
  else if o is TPyBytes then
    TPyBytes(o).put(pyidx_at(pyvar_at_index(index)), Integer(pyvar_to_int(val)))
  else if o is TPyDict then
  begin
    di := TPyDict(o);
    di.store(index, val);
  end
  else
    raise TypeError.Create(Chr(39) + pytype_name_v(container) + Chr(39) +
         ' object does not support item assignment');
end;

{ container[lo:hi] = value. bytes take a variant RHS holding bytes; lists take a
  list RHS. Omitted bounds arrive as PY_SLICE_OMIT. }
procedure PySliceSet(const container: Variant; lo, hi: Int64; const val: Variant);
var o: TObject;
begin
  if PPyRec(@container)^.VType <> 7 then
  raise TypeError.Create(Chr(39) + PyVarTypeNameOf(container) + Chr(39) +
                           ' object does not support slice assignment');
  o := TObject(Pointer(PPyRec(@container)^.Payload));
  if o is TPyBytes then
    pybytes_setslice_v(TPyBytes(o), lo, hi, val)
  else if o is TPyList then
    pylist_setslice(TPyList(o), lo, hi, TPyList(pyvarobj(val)))
  else
    raise TypeError.Create(Chr(39) + pytype_name_v(container) + Chr(39) +
         ' object does not support slice assignment');
end;

{ del container[index] }
procedure PyDelSubscript(const container: Variant; const index: Variant);
var o: TObject; li: TPyList; di: TPyDict; i, nn: Int64;
begin
  if PPyRec(@container)^.VType <> 7 then
  raise TypeError.Create(Chr(39) + PyVarTypeNameOf(container) + Chr(39) +
                           ' object does not support item deletion');
  o := TObject(Pointer(PPyRec(@container)^.Payload));
  if o is TPyList then
  begin
    li := TPyList(o); nn := li.count; i := pyvar_to_int(index);
    if i < 0 then i := i + nn;
    if (i < 0) or (i >= nn) then raise IndexError.Create('list index out of range');
    li.pop_at(i);
  end
  else if o is TPyDict then
    TPyDict(o).remove(index)
  else
    raise TypeError.Create(Chr(39) + pytype_name_v(container) + Chr(39) +
         ' object does not support item deletion');
end;

{ ---- tokenizer ---- }

var
  { token arrays (module-global; EvalPyStmts is not reentrant across a single
    source, which is fine — uforth runs one block body at a time) }
  TkKind:  array of Integer;
  TkText:  array of AnsiString;
  TkInt:   array of Int64;
  TkFloat: array of Double;
  TkN:     Integer;

  Src:  AnsiString;
  SLen: Integer;
  Pos:  Integer;      { 1-based cursor into Src during tokenize }
  Cur:  Integer;      { current token index during eval }

  EnvG: TPyDict;   { host-provided globals (read-only here); holds "vm" etc. }
  { host-provided LOCALS — exec(src, g, l)'s third argument. Consulted on a name
    MISS rather than copied in at entry: copying would put every pre-existing
    entry into LclNames, and LclFind is a linear scan, so seeding an N-entry
    namespace would make every name lookup in the exec'd source O(N). uforth
    calls exec in a hot loop against a namespace that grows across a run, so
    that cost is not hypothetical. A miss here is one dict indexof.
    bug-n-exec-builtin-is-a-silent-no-op-and-eval-is-absent }
  EnvL: TPyDict;
  { the last exec's two namespaces, held: `__body__` runs after exec returned, and
    `exec(src, {"f": f}, ns)` has dropped the literal by then }
  EnvHoldG, EnvHoldL: Variant;

  { Local scope kept as parallel arrays rather than a TPyDict: TPyDict keyed by a
    Variant boxed from an AnsiString is unreliable (store/indexof box the string
    inconsistently, and a heap key's bytes go stale — see the boxing landmine in
    pylib). Owned AnsiString names compared with `=` are exact and stable. }
  LclNames: array of AnsiString;
  LclVals:  array of Variant;
  LclN:     Integer;

  { Control-flow state. `Executing` gates side effects: while walking a
    not-taken branch (if/elif/else, or a while/for that skips its body once to
    advance past it) the grammar is still consumed but calls don't dispatch,
    stores don't write, and undefined names resolve to None instead of erroring.
    `BreakFlag` unwinds the innermost loop. }
  Executing: Boolean;
  BreakFlag: Boolean;
  { set by ExecStatement when the statement was a compound block (if/while/for):
    such a statement self-terminates at its DEDENT, so no `;`/NL separator follows. }
  StmtWasCompound: Boolean;

  { nested `def` functions: name -> (body token position, comma-joined params).
    A call saves/restores the local scope + cursor for a fresh function frame. }
  FnName:    array of AnsiString;
  FnBodyPos: array of Integer;
  { comma-joined; `b=` is a parameter with a default, the k-th such one's value
    being the k-th entry of the list in FnDflt }
  FnParams:  array of AnsiString;
  FnDflt:    array of Variant;
  FnN:       Integer;
  ReturnFlag:  Boolean;
  ReturnValue: Variant;

procedure AddTok(kind: Integer; const text: AnsiString; iv: Int64; fv: Double);
begin
  if TkN >= Length(TkKind) then
  begin
    if Length(TkKind) = 0 then SetLength(TkKind, 64)
    else SetLength(TkKind, Length(TkKind) * 2);
    SetLength(TkText, Length(TkKind));
    SetLength(TkInt, Length(TkKind));
    SetLength(TkFloat, Length(TkKind));
  end;
  TkKind[TkN] := kind;
  TkText[TkN] := text;
  TkInt[TkN] := iv;
  TkFloat[TkN] := fv;
  TkN := TkN + 1;
end;

function IsDigit(c: Char): Boolean;
begin
  IsDigit := (c >= '0') and (c <= '9');
end;

function IsHexDigit(c: Char): Boolean;
begin
  IsHexDigit := IsDigit(c) or ((c >= 'a') and (c <= 'f')) or
                ((c >= 'A') and (c <= 'F'));
end;

function IsIdentStart(c: Char): Boolean;
begin
  IsIdentStart := ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z'))
                  or (c = '_');
end;

function IsIdentChar(c: Char): Boolean;
begin
  IsIdentChar := IsIdentStart(c) or IsDigit(c);
end;

function HexVal(c: Char): Int64;
begin
  if IsDigit(c) then HexVal := Ord(c) - Ord('0')
  else if (c >= 'a') and (c <= 'f') then HexVal := Ord(c) - Ord('a') + 10
  else HexVal := Ord(c) - Ord('A') + 10;
end;

{ MALFORMED SOURCE IS THE PROGRAM'S ERROR AND CPython CALLS IT SyntaxError. This
  is reached only from exec()/eval(), i.e. from source the program itself supplied
  at run time, so a process exit took the decision away from the one place that
  could have handled it. The 'pyeval tokenizer: ' prefix is gone because the
  exception's own type now carries that: CPython says `SyntaxError: invalid
  syntax`, not a prefixed line. }
procedure TokError(const msg: AnsiString);
begin
  raise SyntaxError.Create(msg);
end;

function PyEscQuote(const s: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(s) do
  begin
    if s[i] = '''' then Result := Result + '''''' else Result := Result + s[i];
  end;
end;

{ Source-level f-string desugar: rewrite `f'lit{expr:spec}lit'` into
  `('lit' + __fmt(expr, 'spec') + 'lit')` before tokenizing, so the normal
  expression grammar evaluates the holes. Normal string literals are copied
  verbatim (never rewritten). Nested brackets inside a hole are respected;
  `{{`/`}}` are literal braces; a `!r`/`!s`/`!a` conversion is parsed and
  ignored. Keeps f-strings out of the tokenizer/evaluator entirely. }
function PreprocessFStrings(const src: AnsiString): AnsiString;
var
  i, n, depth: Integer;
  c, q, ch: Char;
  outp, seg, hole, spec: AnsiString;
  prevIdent, needPlus: Boolean;
begin
  outp := ''; i := 1; n := Length(src); prevIdent := False;
  while i <= n do
  begin
    c := src[i];
    { normal string literal — copy verbatim }
    if (c = '''') or (c = '"') then
    begin
      q := c; outp := outp + c; i := i + 1;
      while (i <= n) and (src[i] <> q) do
      begin
        if (src[i] = '\') and (i < n) then begin outp := outp + src[i]; i := i + 1; end;
        outp := outp + src[i]; i := i + 1;
      end;
      if i <= n then begin outp := outp + src[i]; i := i + 1; end;
      prevIdent := False;
      continue;
    end;
    { f-string prefix (f/F not part of a longer identifier, followed by a quote) }
    if ((c = 'f') or (c = 'F')) and (not prevIdent) and (i < n)
       and ((src[i+1] = '''') or (src[i+1] = '"')) then
    begin
      q := src[i+1]; i := i + 2;
      outp := outp + '(';
      seg := ''; needPlus := False;
      while (i <= n) and (src[i] <> q) do
      begin
        ch := src[i];
        if (ch = '{') and (i < n) and (src[i+1] = '{') then begin seg := seg + '{'; i := i + 2; end
        else if (ch = '}') and (i < n) and (src[i+1] = '}') then begin seg := seg + '}'; i := i + 2; end
        else if ch = '{' then
        begin
          if seg <> '' then
          begin
            if needPlus then outp := outp + ' + ';
            outp := outp + '''' + PyEscQuote(seg) + '''';
            needPlus := True; seg := '';
          end;
          i := i + 1; hole := ''; depth := 0;
          while (i <= n) and not ((depth = 0) and
                 ((src[i] = '}') or (src[i] = ':') or (src[i] = '!'))) do
          begin
            if (src[i] = '(') or (src[i] = '[') or (src[i] = '{') then depth := depth + 1
            else if (src[i] = ')') or (src[i] = ']') or (src[i] = '}') then depth := depth - 1;
            hole := hole + src[i]; i := i + 1;
          end;
          spec := '';
          if (i <= n) and (src[i] = '!') then
          begin i := i + 1; if i <= n then i := i + 1; end;   { !r/!s/!a — ignored }
          if (i <= n) and (src[i] = ':') then
          begin
            i := i + 1;
            while (i <= n) and (src[i] <> '}') do begin spec := spec + src[i]; i := i + 1; end;
          end;
          if (i <= n) and (src[i] = '}') then i := i + 1;
          if needPlus then outp := outp + ' + ';
          outp := outp + '__fmt(' + hole + ', ''' + PyEscQuote(spec) + ''')';
          needPlus := True;
        end
        else begin seg := seg + ch; i := i + 1; end;
      end;
      if i <= n then i := i + 1;   { closing quote }
      if seg <> '' then
      begin
        if needPlus then outp := outp + ' + ';
        outp := outp + '''' + PyEscQuote(seg) + '''';
        needPlus := True;
      end;
      if not needPlus then outp := outp + '''''';   { empty f-string }
      outp := outp + ')';
      prevIdent := False;
    end
    else
    begin
      outp := outp + c;
      prevIdent := IsIdentChar(c);
      i := i + 1;
    end;
  end;
  Result := outp;
end;

procedure Tokenize(const s: AnsiString);
var
  c, c2, hc: Char;
  start, hv, hk: Integer;
  ident, op, slit: AnsiString;
  iv, dg: Int64;
  fv, scale: Double;
  isFloat, ovf: Boolean;
  atLineStart: Boolean;
  col, sp: Integer;
  indent: array of Integer;   { indentation stack; indent[0] = 0 }
  nInd: Integer;
begin
  Src := s; SLen := Length(s); Pos := 1; TkN := 0;
  SetLength(indent, 64); indent[0] := 0; nInd := 1;
  atLineStart := True;
  while Pos <= SLen do
  begin
    { Python offside rule: at the start of each logical (non-blank, non-comment)
      line, compare leading-whitespace width to the indent stack and emit
      INDENT / DEDENT tokens. Blank and comment-only lines never change indent. }
    if atLineStart then
    begin
      sp := Pos; col := 0;
      while (sp <= SLen) and ((Src[sp] = ' ') or (Src[sp] = #9)) do
      begin col := col + 1; sp := sp + 1; end;
      { blank line or comment-only line: consume through its newline, no change }
      if (sp > SLen) or (Src[sp] = #10) or (Src[sp] = #13) or (Src[sp] = '#') then
      begin
        while (Pos <= SLen) and (Src[Pos] <> #10) do Pos := Pos + 1;
        if Pos <= SLen then Pos := Pos + 1;   { the newline }
        continue;   { still atLineStart }
      end;
      Pos := sp;   { skip the leading whitespace }
      if col > indent[nInd-1] then
      begin
        if nInd >= Length(indent) then SetLength(indent, Length(indent) * 2);
        indent[nInd] := col; nInd := nInd + 1;
        AddTok(PK_INDENT, '', 0, 0);
      end
      else
        while (nInd > 1) and (col < indent[nInd-1]) do
        begin nInd := nInd - 1; AddTok(PK_DEDENT, '', 0, 0); end;
      atLineStart := False;
    end;
    c := Src[Pos];
    if c = #10 then
    begin
      AddTok(PK_NL, '', 0, 0);
      Pos := Pos + 1;
      atLineStart := True;
      continue;
    end;
    { whitespace (not newline) }
    if (c = ' ') or (c = #9) or (c = #13) then
    begin
      Pos := Pos + 1;
      continue;
    end;
    { comment (to end of line; the newline is handled at the top of the loop) }
    if c = '#' then
    begin
      while (Pos <= SLen) and (Src[Pos] <> #10) do Pos := Pos + 1;
      continue;
    end;
    { number }
    if IsDigit(c) then
    begin
      { hex — overflow past Int64 becomes a promo big-literal token }
      if (c = '0') and (Pos + 1 <= SLen) and
         ((Src[Pos+1] = 'x') or (Src[Pos+1] = 'X')) then
      begin
        start := Pos;
        Pos := Pos + 2;
        iv := 0; ovf := False;
        if (Pos > SLen) or (not IsHexDigit(Src[Pos])) then
          TokError('malformed hex literal');
        while (Pos <= SLen) and (IsHexDigit(Src[Pos]) or (Src[Pos] = '_')) do
        begin
          if Src[Pos] <> '_' then
          begin
            dg := HexVal(Src[Pos]);
            if iv > (High(Int64) - dg) div 16 then ovf := True;
            if not ovf then iv := iv * 16 + dg;
          end;
          Pos := Pos + 1;
        end;
        if ovf then AddTok(PK_BIGINT, Copy(Src, start, Pos - start), 0, 0)
        else AddTok(PK_INT, '', iv, 0);
        continue;
      end;
      { decimal int or float }
      start := Pos;
      iv := 0; isFloat := False; ovf := False;
      while (Pos <= SLen) and (IsDigit(Src[Pos]) or (Src[Pos] = '_')) do
      begin
        if Src[Pos] <> '_' then
        begin
          dg := Ord(Src[Pos]) - Ord('0');
          if iv > (High(Int64) - dg) div 10 then ovf := True;
          if not ovf then iv := iv * 10 + dg;
        end;
        Pos := Pos + 1;
      end;
      fv := iv;
      if (Pos <= SLen) and (Src[Pos] = '.') then
      begin
        isFloat := True;
        Pos := Pos + 1;
        while (Pos <= SLen) and (IsDigit(Src[Pos]) or (Src[Pos] = '_')) do Pos := Pos + 1;
      end;
      { an EXPONENT -- `1e3`, `2.5E-3`. Refused by name until 2026-11-11, which
        made `lambda: 1e3` a compile-time refusal (the lambda body is rebuilt as
        text and re-lexed here). Only when a digit follows the optional sign, so
        `2e` / `2ex` still end the number where CPython's tokenizer would
        complain on its own terms.
        bug-n-pyeval-cannot-read-an-exponent-float-literal }
      if (Pos <= SLen) and ((Src[Pos] = 'e') or (Src[Pos] = 'E')) then
      begin
        dg := Pos + 1;
        if (dg <= SLen) and ((Src[dg] = '+') or (Src[dg] = '-')) then dg := dg + 1;
        if (dg <= SLen) and IsDigit(Src[dg]) then
        begin
          isFloat := True;
          Pos := dg;
          while (Pos <= SLen) and (IsDigit(Src[Pos]) or (Src[Pos] = '_')) do Pos := Pos + 1;
        end;
      end;
      { The value of a float literal comes from the SAME parser float(str) uses,
        on the literal's own text: the digit-by-digit `scale * 0.1` accumulation
        this replaced is not correctly rounded, so `0.3` read here and `0.3`
        compiled could differ in the last place (the second half of the same
        ticket). }
      if isFloat then
        fv := pyfloat_parse(pystr_replace(Copy(Src, start, Pos - start), '_', ''));
      if isFloat then AddTok(PK_FLOAT, '', 0, fv)
      else if ovf then AddTok(PK_BIGINT, Copy(Src, start, Pos - start), 0, 0)
      else AddTok(PK_INT, '', iv, 0);
      continue;
    end;
    { identifier / keyword }
    if IsIdentStart(c) then
    begin
      { reject f-strings up front (M1-rest) }
      if ((c = 'f') or (c = 'F')) and (Pos + 1 <= SLen) and
         ((Src[Pos+1] = '''') or (Src[Pos+1] = '"')) then
        TokError('f-strings not supported in M1');
      { b'...' — a BYTES literal: scan like a string, tag PK_BYTES }
      if ((c = 'b') or (c = 'B')) and (Pos + 1 <= SLen) and
         ((Src[Pos+1] = '''') or (Src[Pos+1] = '"')) then
      begin
        Pos := Pos + 1;
        c2 := Src[Pos];
        Pos := Pos + 1;
        slit := '';
        while (Pos <= SLen) and (Src[Pos] <> c2) do
        begin
          if (Src[Pos] = '\') and (Pos + 1 <= SLen) then
          begin
            Pos := Pos + 1;
            case Src[Pos] of
              'n': slit := slit + #10;
              't': slit := slit + #9;
              'r': slit := slit + #13;
              '\': slit := slit + '\';
              '''': slit := slit + '''';
              '"': slit := slit + '"';
              '0': slit := slit + #0;
              'x':
                begin
                  hv := 0;
                  if (Pos + 2 <= SLen) then
                  begin
                    for hk := 1 to 2 do
                    begin
                      Pos := Pos + 1;
                      hc := Src[Pos];
                      if (hc >= '0') and (hc <= '9') then hv := hv * 16 + Ord(hc) - 48
                      else if (hc >= 'a') and (hc <= 'f') then hv := hv * 16 + Ord(hc) - 87
                      else if (hc >= 'A') and (hc <= 'F') then hv := hv * 16 + Ord(hc) - 55;
                    end;
                  end;
                  slit := slit + Chr(hv);
                end;
            else
              slit := slit + Src[Pos];
            end;
          end
          else
            slit := slit + Src[Pos];
          Pos := Pos + 1;
        end;
        if Pos > SLen then TokError('unterminated bytes literal');
        Pos := Pos + 1;
        AddTok(PK_BYTES, slit, 0, 0);
        continue;
      end;
      start := Pos;
      while (Pos <= SLen) and IsIdentChar(Src[Pos]) do Pos := Pos + 1;
      ident := Copy(Src, start, Pos - start);
      AddTok(PK_NAME, ident, 0, 0);
      continue;
    end;
    { string literal }
    if (c = '''') or (c = '"') then
    begin
      c2 := c;
      Pos := Pos + 1;
      slit := '';
      while (Pos <= SLen) and (Src[Pos] <> c2) do
      begin
        if (Src[Pos] = '\') and (Pos + 1 <= SLen) then
        begin
          Pos := Pos + 1;
          case Src[Pos] of
            'n': slit := slit + #10;
            't': slit := slit + #9;
            'r': slit := slit + #13;
            '\': slit := slit + '\';
            '''': slit := slit + '''';
            '"': slit := slit + '"';
            '0': slit := slit + #0;
            'x':
              begin
                hv := 0;
                if (Pos + 2 <= SLen) then
                  for hk := 1 to 2 do
                  begin
                    Pos := Pos + 1;
                    hc := Src[Pos];
                    if (hc >= '0') and (hc <= '9') then hv := hv * 16 + Ord(hc) - 48
                    else if (hc >= 'a') and (hc <= 'f') then hv := hv * 16 + Ord(hc) - 87
                    else if (hc >= 'A') and (hc <= 'F') then hv := hv * 16 + Ord(hc) - 55;
                  end;
                slit := slit + Chr(hv);
              end;
          else
            slit := slit + Src[Pos];
          end;
        end
        else
          slit := slit + Src[Pos];
        Pos := Pos + 1;
      end;
      if Pos > SLen then TokError('unterminated string');
      Pos := Pos + 1;   { closing quote }
      AddTok(PK_STR, slit, 0, 0);
      continue;
    end;
    { operators / punctuation — longest match first }
    c2 := #0;
    if Pos + 1 <= SLen then c2 := Src[Pos+1];
    { 3-char: //= <<= >>= }
    if ((c = '/') and (c2 = '/') and (Pos+2 <= SLen) and (Src[Pos+2] = '=')) then
    begin AddTok(PK_OP, '//=', 0, 0); Pos := Pos + 3; continue; end;
    if ((c = '<') and (c2 = '<') and (Pos+2 <= SLen) and (Src[Pos+2] = '=')) then
    begin AddTok(PK_OP, '<<=', 0, 0); Pos := Pos + 3; continue; end;
    if ((c = '>') and (c2 = '>') and (Pos+2 <= SLen) and (Src[Pos+2] = '=')) then
    begin AddTok(PK_OP, '>>=', 0, 0); Pos := Pos + 3; continue; end;
    { 2-char }
    op := '';
    if (c = '/') and (c2 = '/') then op := '//'
    else if (c = '*') and (c2 = '*') then op := '**'
    else if (c = '<') and (c2 = '<') then op := '<<'
    else if (c = '>') and (c2 = '>') then op := '>>'
    else if (c = '<') and (c2 = '=') then op := '<='
    else if (c = '>') and (c2 = '=') then op := '>='
    else if (c = '=') and (c2 = '=') then op := '=='
    else if (c = '!') and (c2 = '=') then op := '!='
    else if (c = '+') and (c2 = '=') then op := '+='
    else if (c = '-') and (c2 = '=') then op := '-='
    else if (c = '*') and (c2 = '=') then op := '*='
    else if (c = '%') and (c2 = '=') then op := '%='
    else if (c = '&') and (c2 = '=') then op := '&='
    else if (c = '|') and (c2 = '=') then op := '|='
    else if (c = '^') and (c2 = '=') then op := '^=';
    if op <> '' then
    begin AddTok(PK_OP, op, 0, 0); Pos := Pos + 2; continue; end;
    { 1-char }
    case c of
      '+', '-', '*', '/', '%', '&', '|', '^', '~',
      '<', '>', '=', '(', ')', '[', ']', ',', ':', '.', ';', '{', '}', '@':
        begin
          AddTok(PK_OP, Copy(Src, Pos, 1), 0, 0);
          Pos := Pos + 1;
        end;
    else
      TokError('unexpected character ' + Copy(Src, Pos, 1));
    end;
  end;
  { close any open blocks at end of input }
  if (TkN > 0) and (TkKind[TkN-1] <> PK_NL) then AddTok(PK_NL, '', 0, 0);
  while nInd > 1 do begin nInd := nInd - 1; AddTok(PK_DEDENT, '', 0, 0); end;
  AddTok(PK_EOF, '', 0, 0);
end;

{ ---- evaluator (recursive descent; every node returns via a var-out param) ---- }

{ THIS IS A FUNNEL WITH 57 CALLERS AND THEY ARE NOT ONE EXCEPTION TYPE, which is
  why it still halts after the sites around it became raises. The messages reaching
  here divide at least three ways by what CPython would have raised: SyntaxError
  ('def: expected a name', 'expected an indented block'), TypeError ('abs() expects
  1 arg', 'cannot call method <m> on this value') and NotImplementedError
  ('augmented slice assignment not supported', 'genexp: unsupported iterable').
  So the one change that cannot be made is converting EvalError itself: whatever
  single type it raised would be the wrong type for most of its callers, and a
  program that CATCHES a wrong classification is worse off than one that saw an
  honest halt. Triaging the 57 sites is a real item and is named in the LOGBOOK;
  it is not a tidy-up of this procedure. }
procedure EvalError(const msg: AnsiString);
begin
  raise SyntaxError.Create(msg);
end;

function CurKind: Integer;
begin
  CurKind := TkKind[Cur];
end;

function CurText: AnsiString;
begin
  CurText := TkText[Cur];
end;

function IsOp(const s: AnsiString): Boolean;
begin
  IsOp := (TkKind[Cur] = PK_OP) and (TkText[Cur] = s);
end;

function IsKw(const s: AnsiString): Boolean;
begin
  IsKw := (TkKind[Cur] = PK_NAME) and (TkText[Cur] = s);
end;

procedure Advance;
begin
  if TkKind[Cur] <> PK_EOF then Cur := Cur + 1;
end;

procedure ExpectOp(const s: AnsiString);
begin
  if not IsOp(s) then EvalError('expected ' + s);
  Advance;
end;

function LclFind(const name: AnsiString): Integer;
var i: Integer;
begin
  LclFind := -1;
  for i := 0 to LclN - 1 do
    if LclNames[i] = name then begin LclFind := i; Exit; end;
end;

procedure LclSet(const name: AnsiString; const v: Variant);
var i: Integer;
begin
  i := LclFind(name);
  if i >= 0 then begin LclVals[i] := v; Exit; end;
  if LclN >= Length(LclNames) then
  begin
    if Length(LclNames) = 0 then SetLength(LclNames, 16)
    else SetLength(LclNames, Length(LclNames) * 2);
    SetLength(LclVals, Length(LclNames));
  end;
  LclNames[LclN] := name;
  LclVals[LclN] := v;
  LclN := LclN + 1;
end;

{ Python type objects (int/str/…) as first-class values, needed by isinstance's
  second argument. Encoded in a pyeval-internal variant tag 100 whose payload is
  the VT_* the type maps to (int->2, float->3, bool->4, str->6, bytes/list/dict
  use their container discriminators 7/107/207). -1 if `name` is not a type. }
const PY_TYPETAG = 100;
function PyTypeCode(const name: AnsiString): Int64;
begin
  if (name = 'int') then PyTypeCode := 2
  else if (name = 'float') then PyTypeCode := 3
  else if (name = 'bool') then PyTypeCode := 4
  else if (name = 'str') then PyTypeCode := 6
  else if (name = 'bytes') or (name = 'bytearray') then PyTypeCode := 7
  else if (name = 'list') or (name = 'tuple') then PyTypeCode := 107  { a tuple IS a TPyList }
  else if (name = 'dict') then PyTypeCode := 207
  else PyTypeCode := -1;
end;

procedure LclDelete(const name: AnsiString);
var i, j: Integer;
begin
  i := LclFind(name);
  if i < 0 then Exit;
  for j := i to LclN - 2 do
  begin LclNames[j] := LclNames[j+1]; LclVals[j] := LclVals[j+1]; end;
  LclN := LclN - 1;
end;

function FnFind(const name: AnsiString): Integer;
var i: Integer;
begin
  FnFind := -1;
  for i := 0 to FnN - 1 do
    if FnName[i] = name then begin FnFind := i; Exit; end;
end;

procedure FnRegister(const name: AnsiString; bodyPos: Integer; const params: AnsiString;
                     const dflt: Variant);
var i: Integer;
begin
  i := FnFind(name);
  if i >= 0 then
  begin FnBodyPos[i] := bodyPos; FnParams[i] := params; FnDflt[i] := dflt; Exit; end;
  if FnN >= Length(FnName) then
  begin
    if Length(FnName) = 0 then SetLength(FnName, 8)
    else SetLength(FnName, Length(FnName) * 2);
    SetLength(FnBodyPos, Length(FnName));
    SetLength(FnParams, Length(FnName));
    SetLength(FnDflt, Length(FnName));
  end;
  FnName[FnN] := name; FnBodyPos[FnN] := bodyPos; FnParams[FnN] := params;
  FnDflt[FnN] := dflt;
  FnN := FnN + 1;
end;

{ ---- persistent closures: a nested `def` captured as a VALUE (M2c) ---- }
{ A pyeval `def` used as a value — passed to a host method (uforth's
  `vm.define_word(name, native=_w)`) and called back much later as
  `word.native(vm2)` — must OUTLIVE its EvalPyStmts: Tokenize reuses the global
  token buffer on the next exec, and the enclosing locals (`name`) are gone too.
  So snapshot the whole token buffer, the body position, the params, and the
  enclosing locals into a persistent record. Boxed as a VT_PYCLOSURE (tag 9)
  variant whose payload is the record index; the reverse bridge (NilPy's
  PyMakeDynCall) sees the tag and routes the call to PyClosureCall1. }
{ MIRRORS compiler/defs.inc's VT_PYCLOSURE_TAG / VT_BOUNDFN_TAG — a builtin unit
  cannot see defs.inc, so the numbers are written twice and MUST be changed
  together. The compiler side is what the variant clear/retain emitters test
  against; this side is what stamps the tag. }
const VT_PYCLOSURE = 9;
      VT_BOUNDFN   = 10;
      { …and the two STATIC-address arms of the same family. Neither payload is
        a heap block, so neither joins the object-tag lists; they exist so the
        callee guard can tell code and a class apart from an integer. }
      VT_CLASSREF  = 11;
      VT_CALLABLE  = 12;
      VT_BTYPE     = 13;   { a BUILTIN type used as a value — converts }
{ The two tags PyNotCallable still names by number. Same mirror rule as the
  block above — they restate compiler/defs.inc's VT_BOUNDMETHOD / VT_OBJECT and
  must change with them. Prefixed VT_NC_ so the duplicate names cannot collide
  with anything a later include brings in.

  This list used to hold VT_INT/VT_DOUBLE/VT_BOOL/VT_CHAR/VT_STRING/
  VT_PROMO_BASE too, because the guard was a REFUSAL list. It is an allow-list
  now (see PyNotCallable), so the non-callable tags do not need naming at all —
  which is the point: a tag nobody thought about is refused by default instead
  of being let through. }
const VT_NC_BOUNDMETHOD = 8;
      VT_NC_OBJECT      = 7;
type
  TPyClosure = record
    Kinds:  array of Integer;
    Texts:  array of AnsiString;
    Ints:   array of Int64;
    Floats: array of Double;
    NTok:   Integer;
    BodyPos: Integer;
    Params:  AnsiString;
    CapNames: array of AnsiString;
    CapVals:  array of Variant;
    CapN:    Integer;
    { True for a closure built from raw SOURCE (pyclosure_src_new): its body is
      a FLAT statement stream at indent 0, run by a top-level loop rather than
      ExecSuite's after-a-colon suite grammar. }
    FlatSrc: Boolean;
    { The legal argument-count RANGE, ReqN..TotN, or ReqN = -1 for "arity
      unknown, do not check". Recorded by the builder rather than counted from
      Params, because the two disagree: a closure built for a nested DEF binds
      its defaults as captures and leaves them out of Params, so a count read
      off Params under-counts and would reject a legal call. Only the lambda
      lowering calls pyclosure_setarity, so every other builder stays lenient —
      which is what keeps the callback bridges working. }
    ReqN: Integer;
    TotN: Integer;
    Dflt: Variant;      { the defaults of the `b=` parameters: see FnParams }
    { exec's globals, for a def exec published: its body resolves names there,
      at call time, as a Python function does. Unset for every other closure. }
    Globals: Variant;
  end;
  { A closure passed to a Callable/Pointer host param (uforth's
    `define_word(name, native=_w)`) is stored in the class's Pointer-typed field
    (Word.native) and later called as `word.native(vm2)` — an indirect call
    through a raw pointer, NOT the Variant dynamic-call path. So the value living
    in that field must be a POINTER that the call site can tell apart from a real
    compiled function address. A TClosureObj does that: its first word is a fixed
    Magic sentinel (the address of a pyeval global), which a real code pointer's
    first instruction bytes will not match, so `word.native(vm2)` can branch —
    closure -> PyClosureCallPtr, real fn -> the plain indirect call. }
  TClosureObj = record
    Magic: Pointer;
    Cidx:  Int64;
  end;
  PClosureObj = ^TClosureObj;
var
  Closures: array of TPyClosure;
  ClosureN: Integer;

  PyClosureMagicMarker: Integer;   { its ADDRESS is the closure sentinel }

{ Recycle stack of dead Closures[] rows (feature-nilpy-object-reclamation):
  a closure OBJECT is a refcounted RAW2 block; when it dies, PyEvalClosureFree
  releases the row's captures and token refs and parks the index here for the
  next creator. }
var
  ClosureFreeStk: array of Integer;
  ClosureFreeN: Integer;

{ TWO object families share the RAW2 population and therefore the one finalize
  hook, told apart by their first word. The bound-fn half is implemented below,
  next to its own type — TBoundFnObj is declared after this point. }
procedure PyBoundFnFreeIfMine(objp: Pointer; var handled: Boolean); forward;
procedure PyOwnedCellFreeIfMine(objp: Pointer; var handled: Boolean); forward;

procedure PyEvalClosureFree(objp: Pointer);
var c, i: Integer; wasBoundFn: Boolean;
begin
  if objp = nil then Exit;
  wasBoundFn := False;
  PyBoundFnFreeIfMine(objp, wasBoundFn);
  if wasBoundFn then Exit;
  if PClosureObj(objp)^.Magic <> @PyClosureMagicMarker then
  begin
    PyOwnedCellFreeIfMine(objp, wasBoundFn);
    Exit;
  end;
  c := Integer(PClosureObj(objp)^.Cidx);
  if (c < 0) or (c >= ClosureN) then Exit;
  Closures[c].Kinds := nil;
  Closures[c].Texts := nil;
  Closures[c].Ints := nil;
  Closures[c].Floats := nil;
  for i := 0 to Closures[c].CapN - 1 do
  begin
    Closures[c].CapNames[i] := '';
    Closures[c].CapVals[i] := 0;   { variant := int releases any payload }
  end;
  SetLength(Closures[c].CapNames, 0);
  SetLength(Closures[c].CapVals, 0);
  Closures[c].CapN := 0;
  Closures[c].Params := '';
  Closures[c].Dflt := 0;
  Closures[c].Globals := 0;
  Closures[c].NTok := 0;
  if ClosureFreeN >= Length(ClosureFreeStk) then
  begin
    if Length(ClosureFreeStk) = 0 then SetLength(ClosureFreeStk, 16)
    else SetLength(ClosureFreeStk, Length(ClosureFreeStk) * 2);
  end;
  ClosureFreeStk[ClosureFreeN] := c;
  ClosureFreeN := ClosureFreeN + 1;
end;

{ Pop a recycled registry row, or mint a fresh one. }
function PyClosureAllocRow: Integer;
{ Hand back a row in a DEFINED state. A recycled row used to arrive holding its
  predecessor's BodyPos / FlatSrc / ReqN / TotN — precisely the four fields
  PyEvalClosureFree does not clear AND PyMakeClosure does not set, so a nested
  `def` captured as a value inherited them wholesale:

    * ReqN/TotN — a recycled row from a LAMBDA (the only builder that calls
      pyclosure_setarity) made the new closure claim the lambda's arity, so
      uforth's `0 VALUE ii` died with "<lambda>() takes 0 positional arguments
      but 1 were given" while its `def _w(vm2)` plainly takes one. Every builder
      except the lambda lowering is meant to be LENIENT (ReqN = -1); this is
      what silently made one of them strict, and strict about the wrong number.
    * FlatSrc — a recycled row from pyclosure_src_new would run a nested def's
      INDENTED body under the flat top-level grammar. Not observed in the wild,
      same root, closed here rather than left to be found the hard way.

  Resetting HERE rather than in each builder: the free path and the builders
  between them covered five of the nine fields, and the four that fell through
  are the ones no one owned. One owner, every field.
  bug-nilpy-pyeval-lambda-host-word-arity-mismatch }
var c: Integer;
begin
  if ClosureFreeN > 0 then
  begin
    ClosureFreeN := ClosureFreeN - 1;
    c := ClosureFreeStk[ClosureFreeN];
  end
  else
  begin
    if ClosureN >= Length(Closures) then
    begin
      if Length(Closures) = 0 then SetLength(Closures, 8)
      else SetLength(Closures, Length(Closures) * 2);
    end;
    c := ClosureN;
    ClosureN := ClosureN + 1;
  end;
  Closures[c].Kinds := nil;
  Closures[c].Texts := nil;
  Closures[c].Ints := nil;
  Closures[c].Floats := nil;
  Closures[c].NTok := 0;
  Closures[c].BodyPos := 0;
  Closures[c].Params := '';
  SetLength(Closures[c].CapNames, 0);
  SetLength(Closures[c].CapVals, 0);
  Closures[c].CapN := 0;
  Closures[c].FlatSrc := False;
  Closures[c].ReqN := -1;      { lenient unless the builder says otherwise }
  Closures[c].TotN := -1;
  Closures[c].Dflt := 0;
  Closures[c].Globals := 0;
  PyClosureAllocRow := c;
end;

{ THE ONE STATIC EDGE FROM CALLABLE DISPATCH INTO THE INTERPRETER, CUT ON
  PURPOSE -- and the reason is a size one, measured, not a style one.

  PyClosureInvoke IS the tree-walking interpreter: it saves and restores the
  token buffer, the locals and the function table, and runs a body through
  ExecStatement. Every `pyclosure_is(o)` arm below used to CALL it directly,
  and those arms live in the routines a compiled NilPy program actually
  reaches -- pyvar_callv0..4, PyCallKey1, pyclosure_call_ptr. So the pass saw
  a static edge from ordinary callable dispatch into the whole evaluator, and
  every NilPy program linked it. Measured 2026-09-20 on examples/esp32/nilpy-c3
  (xtensa, --dce): cutting that one edge takes live code from 1,721,914 B to
  827,330 B, 52% of the image, in a program that never evaluates anything.

  THE INVARIANT THAT MAKES IT SAFE, and it is the whole design: a closure
  object can ONLY come from PyMakeClosureObj, both of whose callers copy the
  interpreter's live token buffer into a Closures[] row. So `pyclosure_is(p)`
  can only be True if PyMakeClosureObj has run, and PyMakeClosureObj installs
  the hook. A True predicate therefore implies a non-nil hook, and the nil arm
  below is unreachable rather than merely unlikely.

  WHAT THE PASS CAN NOW SEE, which is the point: a program that never mints an
  interpreted closure never reaches this install, so nothing roots the
  evaluator and it is dropped. A program that DOES -- the uforth
  `define_word(native=lambda vm: ...)` idiom, where a lambda is stored into a
  Callable FIELD, which the frontend lowers to pyclosure_src_new from the
  body's SOURCE text -- reaches it and correctly pays. That is a reason the
  PASS can check, in place of one only the program's behaviour knew.

  NOT A LAZY HOOK OF THE PyIterCallHook KIND. That one was installed by
  whoever happened to run first, which is what made
  bug-nilpy-min-max-with-a-key-held-in-a-variable-picks-the-numeric-overload
  possible; it is installed unconditionally in this unit's initialization and
  stays that way. This hook is installed at the moment the only object that
  can reach it is created, which is an ordering nothing can race. }
procedure PyClosureInvoke(cidx: Integer; args: TPyList; var res: Variant); forward;

type
  TPyClosureInvokeFn = procedure(cidx: Integer; args: TPyList; var res: Variant);
var
  PyClosureInvokeHook: TPyClosureInvokeFn;

procedure PyCallClosureBody(cidx: Integer; args: TPyList; var res: Variant);
begin
  if PyClosureInvokeHook <> nil then PyClosureInvokeHook(cidx, args, res)
  else res := pynone;   { unreachable -- see the invariant above }
end;


function PyMakeClosureObj(cidx: Int64): Pointer;
var o: PClosureObj;
begin
  PXXObjFinalizeHook := @PyObjFinalize;
  PyClosureFinalizeHook := @PyEvalClosureFree;
  PyCallListHook := @pyvar_callv_kw_star;
  { The interpreter becomes reachable HERE and nowhere else. NOT in
    pyboundfn_new beside the other two: a bound compiled fn is machine code
    and needs no evaluator, and installing it there would root the tree for
    every program that takes a nested def as a value. }
  PyClosureInvokeHook := @PyClosureInvoke;
  PyEvalDispatchWitness := @PyEvalDispatchMark;   { a callable value exists (see PyEvalDispatchMark) }
  o := PClosureObj(PXXObjAllocRaw2(SizeOf(TClosureObj)));
  o^.Magic := @PyClosureMagicMarker;
  o^.Cidx  := cidx;
  PyMakeClosureObj := Pointer(o);
end;

{ ---- bound compiled functions (see interface note) ---- }
type
  TBoundFnObj = record
    Magic:  Pointer;
    Code:   Pointer;
    NBound: Int64;
    A0Var:  Int64;   { 1 = the user argument is a VARIANT param (pass its address) }
    { How many OWN (user-visible) parameters the compiled body takes before its
      lifted capture parameters. The bridge used to assume exactly one and
      always pass a leading argument, so a `def b():` with captures had every
      capture land one register too far right and read garbage
      (bug-nilpy-escaping-closure-captures-unbound-unless-arity-is-one).
      Defaults to 1 in pyboundfn_new, which is what the lambda lifter relies on
      — it injects a dummy own parameter for exactly this reason — so only the
      nested-def path needs to say otherwise, via pyboundfn_setown. }
    NOwn:   Int64;
    { A lambda's DEFAULTED parameters. `lambda x, y=k: x*y` lifts y as a bound
      slot holding k, because that is how the frontend spells a build-time
      default — but y is still a PARAMETER, and `f(3, 4)` must see 4. Without
      these the extra argument was clipped against NOwn and silently dropped,
      so f(3, 4) returned f(3)'s answer with no diagnostic
      (bug-nilpy-a-lambda-call-is-not-arity-checked).

      NDef      how many trailing bound slots are defaulted params.
      NDefBase  the CALLER-side argument index the first of them occupies.
                Not NOwn: a zero-parameter lambda is lifted under a dummy own
                parameter, so `lambda x=j: x` has NOwn=1 while x is the
                caller's argument 0.
      DefVarMask  bit d set = that param is a Variant, so an overriding
                argument travels by ADDRESS like every other variant param. }
    NDef:       Int64;
    NDefBase:   Int64;
    DefVarMask: Int64;
    { What each Bound[] slot (at the end of the record) OWNS, so the finalizer can undo exactly what the
      binder did — the binders are the only writers and each knows its own
      answer, so this is recorded, never guessed from the value:
        BK_PLAIN   0  a copied scalar, or a SHARED frame cell's address; owns nothing
        BK_OBJ     1  pyboundfn_bind_obj retained it
        BK_VARSLOT 2  pyboundfn_bind_var's private 16-byte variant slot
        BK_CELL    3  pyboundfn_bind_cell's private 8-byte cell
        BK_STRSLOT 4  pyboundfn_bind_str's private variant slot holding a str;
                      the bridge passes the string word inside it, not the slot
      THREE BITS PER SLOT packed into one word, not an array: this record is
      allocated once per escaping closure, and the whole point of the change
      that added this field is to make that allocation cheap enough to reclaim
      — a per-slot array grew the object enough to push it into the next
      allocator size class, which MEASURABLY made the still-leaking shapes
      leak more. 20 slots x 3 bits = 60 bits, so one Int64 still holds it; the slots past
      20 have BKindMask2. }
    BKindMask: Int64;
    { A lambda that COLLECTS: `lambda *a: len(a)`. The own-parameter slot at
      this index is the callee's TPyList, and the caller's surplus arguments
      have to be packed into it — work a written call site does at compile
      time (PyPackStarArgs) and which nothing could do here, because the arity
      is only known when the bridge runs. -1 = no star parameter.
      Also the ARITY rule for such a lambda: at least StarIdx arguments, no
      upper bound (a default after `*` is keyword-only in Python and cannot be
      supplied positionally at all). }
    StarIdx: Int64;
    { The callee's SIGNATURE record (EmitPySignatures; PYSIG_OFF_* in
      compiler/defs.inc), or nil when the producer could not supply one. Read
      for parameter NAMES only -- see pyboundfn_setsig. }
    Sig: Pointer;
    { A nested def that collects (`*a`, `**k`): its parameters are not plain
      ones, then defaulted ones -- `def f(x, b=0, *a, sep=1, **k)` -- so each
      slot is filled by its declared position (PyBoundFnCallLayout). 0 for
      everything else. pyboundfn_setstar's argument, see there. }
    Layout: Int64;
    { PY_MAX_CAPS of compiler/defs.inc. A closure with at most 20 bound values --
      nearly every one -- is allocated without the last 8 slots and without
      BKindMask2: test NBound before touching them. }
    Bound:  array[0..27] of Int64;
    BKindMask2: Int64;
  end;
  PBoundFnObj = ^TBoundFnObj;
  TPyBfnWords = array[0..31] of Int64;
  { The caller's arguments as the lifted bound-fn bridge sees them: up to
    PY_BFN_MAXARGS, the widest call a callable value can receive
    (pyvar_callv8). Slots past nargs hold None. }
  TPyBfnArgv = array[0..7] of Variant;
  { A plain compiled def taken as a value: the value IS its code address.
    Declared as returning a VARIANT, because that is what an unannotated
    `def f(): ...` compiles to — and a Variant result travels through a hidden
    destination POINTER (r10 on x86-64), which the callee unconditionally
    copies its result into on the way out. Calling such a def through a
    `: Int64` pointer left r10 holding whatever the last call did, so the
    epilogue's `rep movsb` wrote 16 bytes to a garbage address: every
    `command=` / `after` callback that was a plain def segfaulted the moment it
    RETURNED. A `-> None` callee ignores the destination, so declaring it here
    is safe for both shapes (the caller's slot is a zeroed local either way). }
  TPyCallFn0 = function: Variant;
  TPyCallFn1 = function(const a0: Variant): Variant;
  TPyCallFn2 = function(const a0, a1: Variant): Variant;
  TPyCallFn3 = function(const a0, a1, a2: Variant): Variant;
  TPyCallFn4 = function(const a0, a1, a2, a3: Variant): Variant;
  { The WIDE rungs. A compiled def taken as a VALUE is called through its code
    address, and an indirect call needs a STATIC arity -- there is no variadic
    call in this compiler -- so the ladder is structurally required and only its
    CEILING is a choice. Eight because the widest star-unpack call in the
    lekkerzeilen corpus is seven (`Grid(*row[1:])`), and past the ceiling the
    refusal now names the callee and the ceiling instead of dropping arguments.
    bug-n-a-star-unpack-through-a-callable-value-stops-at-four-arguments }
  TPyCallFn5 = function(const a0, a1, a2, a3, a4: Variant): Variant;
  TPyCallFn6 = function(const a0, a1, a2, a3, a4, a5: Variant): Variant;
  TPyCallFn7 = function(const a0, a1, a2, a3, a4, a5, a6: Variant): Variant;
  TPyCallFn8 = function(const a0, a1, a2, a3, a4, a5, a6, a7: Variant): Variant;
  { Variant results, not Int64: an unannotated NilPy def returns its value
    through a hidden destination pointer the callee always copies into. Through
    an Int64-typed pointer that register held stale data and the callee's
    epilogue wrote 16 bytes over whatever it pointed at — a wild store on every
    lifted-bound-fn callback, which is how Tcl's own command table ended up
    corrupted ("invalid command name pxxcb") in a long-running Tk app. }
  { ONE TYPE PER ARITY, 0..32, with no gaps. There used to be gaps (no TBF10,
    no TBF12, nothing above 13) and the dispatch below rounded UP to the next
    type it had — calling a 10-parameter body through TBF11. Measured: that
    SEGFAULTS, it does not degrade to a wrong value, so every closure whose
    own-params + captures landed on a missing arity crashed (uforth's MARKER
    restore, 1 own + 11 captures = 12, took the ANS coreext word set with it).
    Passing MORE arguments than the body declares is unsafe here whatever the
    reason, so the rule is exact arity, never round up.
    32 is the ceiling the frontend already
    enforces on a lifted signature (MAX_PROC_PARAMS / "too many parameters
    after capture"), so this table now covers everything that can reach it. }
  TBF0  = function: Variant;
  TBF1  = function(a0: Int64): Variant;
  TBF2  = function(a0, a1: Int64): Variant;
  TBF3  = function(a0, a1, a2: Int64): Variant;
  TBF4  = function(a0, a1, a2, a3: Int64): Variant;
  TBF5  = function(a0, a1, a2, a3, a4: Int64): Variant;
  TBF6  = function(a0, a1, a2, a3, a4, a5: Int64): Variant;
  TBF7  = function(a0, a1, a2, a3, a4, a5, a6: Int64): Variant;
  TBF8  = function(a0, a1, a2, a3, a4, a5, a6, a7: Int64): Variant;
  TBF9  = function(a0, a1, a2, a3, a4, a5, a6, a7, a8: Int64): Variant;
  TBF10 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9: Int64): Variant;
  TBF11 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10: Int64): Variant;
  TBF12 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11: Int64): Variant;
  TBF13 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12: Int64): Variant;
  TBF14 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13: Int64): Variant;
  TBF15 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14: Int64): Variant;
  TBF16 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15: Int64): Variant;
  TBF17 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16: Int64): Variant;
  TBF18 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17: Int64): Variant;
  TBF19 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18: Int64): Variant;
  TBF20 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19: Int64): Variant;
  TBF21 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20: Int64): Variant;
  TBF22 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21: Int64): Variant;
  TBF23 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22: Int64): Variant;
  TBF24 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23: Int64): Variant;
  TBF25 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24: Int64): Variant;
  TBF26 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25: Int64): Variant;
  TBF27 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26: Int64): Variant;
  TBF28 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26, a27: Int64): Variant;
  TBF29 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26, a27, a28: Int64): Variant;
  TBF30 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26, a27, a28, a29: Int64): Variant;
  TBF31 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26, a27, a28, a29, a30: Int64): Variant;
  TBF32 = function(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26, a27, a28, a29, a30, a31: Int64): Variant;
const
  { Bound[] slot ownership — see TBoundFnObj.BKindMask. }
  BK_PLAIN   = 0;
  BK_OBJ     = 1;
  BK_VARSLOT = 2;
  BK_CELL    = 3;
  BK_STRSLOT = 4;

{ The three-bit field for slot `idx`. Written by the binders, read by the
  finalizer and the call bridge; nothing else may touch the mask. }
procedure PyBFSetKind(o: PBoundFnObj; idx: Int64; k: Int64);
begin
  if (idx > 19) and (idx <= 27) and (o^.NBound > 20) then
    o^.BKindMask2 := (o^.BKindMask2 and (not (Int64(7) shl ((idx - 20) * 3))))
                     or ((k and 7) shl ((idx - 20) * 3));
  if (idx < 0) or (idx > 19) then Exit;
  o^.BKindMask := (o^.BKindMask and (not (Int64(7) shl (idx * 3))))
                  or ((k and 7) shl (idx * 3));
end;

function PyBFGetKind(o: PBoundFnObj; idx: Int64): Int64;
begin
  PyBFGetKind := BK_PLAIN;
  if (idx > 19) and (idx <= 27) and (o^.NBound > 20) then
    PyBFGetKind := (o^.BKindMask2 shr ((idx - 20) * 3)) and 7;
  if (idx < 0) or (idx > 19) then Exit;
  PyBFGetKind := (o^.BKindMask shr (idx * 3)) and 7;
end;

var
  PyBoundFnMagicMarker: Integer;

function PyBoundFnSigOf(p: Pointer): Pointer;
begin
  PyBoundFnSigOf := nil;
  if (p <> nil) and (PBoundFnObj(p)^.Magic = @PyBoundFnMagicMarker) then
    PyBoundFnSigOf := PBoundFnObj(p)^.Sig;
end;

function pyboundfn_new(code: Pointer; n: Int64; a0var: Int64): Pointer;
var o: PBoundFnObj; i: Integer;
begin
  { A HEADERED refcounted block, not GetMem: the plain block had no refcount, so
    nothing could ever free it and every capture it retained stayed retained.
    RAW2 is the same population TClosureObj uses, and the two are told apart in
    the finalizer by their Magic field — see PyEvalClosureFree. Both hooks are
    installed here as well as in PyMakeClosureObj, because a program may create
    a lifted bound-fn without ever building an interpreted closure. }
  PXXObjFinalizeHook := @PyObjFinalize;
  PyClosureFinalizeHook := @PyEvalClosureFree;
  PyCallListHook := @pyvar_callv_kw_star;
  PyBoundFnSigHook := @PyBoundFnSigOf;   { f.__name__ on a lifted bound-fn }
  PyEvalDispatchWitness := @PyEvalDispatchMark;   { a callable value exists (see PyEvalDispatchMark) }
  i := SizeOf(TBoundFnObj);
  if n <= 20 then i := i - 9 * 8;         { without Bound[20..27], BKindMask2 }
  o := PBoundFnObj(PXXObjAllocRaw2(i));
  o^.Magic := @PyBoundFnMagicMarker;
  o^.Code := code;
  o^.NBound := n;
  o^.A0Var := a0var;
  o^.NOwn := 1;   { the historic assumption; pyboundfn_setown overrides it }
  { NDefBase = -1 means ARITY UNCHECKED. Only the lambda lifter calls
    pyboundfn_setdefaults, so every other bound-fn user — nested defs, the
    callback bridges — keeps the lenient behaviour its comment relies on.
    Read only when NDef > 0 elsewhere, so -1 is inert there.
    bug-nilpy-lifted-lambda-does-not-enforce-arity }
  o^.NDef := 0; o^.NDefBase := -1; o^.DefVarMask := 0;   { no defaulted params unless told }
  o^.BKindMask := 0;
  o^.StarIdx := -1;                                      { pyboundfn_setstar overrides }
  o^.Sig := nil;                                         { pyboundfn_setsig overrides }
  o^.Layout := 0;
  for i := 0 to 19 do o^.Bound[i] := 0;
  if n > 20 then
  begin
    for i := 20 to 27 do o^.Bound[i] := 0;
    o^.BKindMask2 := 0;
  end;
  pyboundfn_new := Pointer(o);
end;

function pyboundfn_setown(obj: Pointer; nown: Int64): Pointer;
{ Chained after pyboundfn_new like the binds are, rather than added as a fourth
  parameter to it: the existing call sites build that call as an AST by hand and
  one of them passes only two arguments, so widening the signature is a bigger
  change than the fix warrants. }
var o: PBoundFnObj;
begin
  o := PBoundFnObj(obj);
  o^.NOwn := nown;
  pyboundfn_setown := obj;
end;

function pyboundfn_setstar(obj: Pointer; si: Int64): Pointer;
{ Chained like setown, and for the same reason. si is the own-parameter index
  of the lambda's `*args` slot. For a def that collects it is the whole
  layout: bits 0-7 the star's index plus one, 8-15 the number of parameters,
  16 always set, 20-35 the parameters with a default, 36-51 the variant ones. }
var o: PBoundFnObj;
begin
  o := PBoundFnObj(obj);
  if si >= 65536 then
  begin
    o^.Layout := si;
    si := (si and 255) - 1;
  end;
  o^.StarIdx := si;
  pyboundfn_setstar := obj;
end;

function pyboundfn_setdefaults(obj: Pointer; base, count, varmask: Int64): Pointer;
{ Declare that `count` bound slots, starting at bound index 0, are DEFAULTED
  parameters whose caller-side positions begin at `base`. Chained after
  pyboundfn_new like setown, and only by the lambda lifter — everything else
  leaves NDef at 0 and keeps the historic behaviour untouched, which is what
  keeps the lenient callback bridges lenient. }
var o: PBoundFnObj;
begin
  o := PBoundFnObj(obj);
  o^.NDefBase := base;
  o^.NDef := count;
  o^.DefVarMask := varmask;
  pyboundfn_setdefaults := obj;
end;

function pyboundfn_setsig(obj: Pointer; sig: Pointer): Pointer;
{ Chained like setown and setstar, for the same reason. `sig` is static .data
  that is never freed, so the carrier owns nothing by holding it -- the same
  non-owning lifetime the tag-8 pair's Sig has, by construction. }
var o: PBoundFnObj;
begin
  o := PBoundFnObj(obj);
  o^.Sig := sig;
  { a nested def without defaults, not told of by setdefaults: called with too
    few arguments its body read a parameter from address nil }
  if (o^.NDefBase < 0) and (o^.StarIdx < 0) and (o^.Layout = 0) then o^.NDefBase := o^.NOwn;
  pyboundfn_setsig := obj;
end;

function pyboundfn_bind_obj(obj: Pointer; idx: Int64; p: Pointer): Pointer;
{ Bind a CLASS capture, taking a reference. The enclosing scope releases its own
  reference when it returns, so binding the bare handle left the closure holding
  a freed object — `def b(): return len(L)` over a captured list answered 0
  once the parent had returned. The matching release is the finalizer's, keyed
  on BK_OBJ. }
var o: PBoundFnObj;
begin
  if p <> nil then PXXObjRetain(p);
  o := PBoundFnObj(obj);
  o^.Bound[idx] := Int64(NativeInt(p));
  PyBFSetKind(o, idx, BK_OBJ);
  pyboundfn_bind_obj := obj;
end;

function pyboundfn_bind(obj: Pointer; idx: Int64; v: Int64): Pointer;
var o: PBoundFnObj;
begin
  o := PBoundFnObj(obj);
  o^.Bound[idx] := v;
  { BK_PLAIN even though it is sometimes an ADDRESS: this is the binder a
    SHARED frame cell (pycell_new) uses, and that cell belongs to the frame and
    to every other closure over it. Freeing it here would dangle the siblings. }
  PyBFSetKind(o, idx, BK_PLAIN);
  pyboundfn_bind := obj;
end;

function pyboundfn_bind_dbl(obj: Pointer; idx: Int64; v: Double): Pointer;
var o: PBoundFnObj;
begin
  o := PBoundFnObj(obj);
  o^.Bound[idx] := PInt64(@v)^;
  PyBFSetKind(o, idx, BK_PLAIN);
  pyboundfn_bind_dbl := obj;
end;

function pyboundfn_is(p: Pointer): Boolean;
begin
  pyboundfn_is := (p <> nil) and (PBoundFnObj(p)^.Magic = @PyBoundFnMagicMarker);
end;

function pycallable_obj_is(p: Pointer): Boolean;
begin
  pycallable_obj_is := (p <> nil) and (pyclosure_is(p) or pyboundfn_is(p));
end;

procedure PyBoundFnFreeIfMine(objp: Pointer; var handled: Boolean);
{ The bound-fn half of the RAW2 finalize hook. Undoes exactly what the binders
  recorded in BKind — no guessing from the value, because a plain Int64 slot and
  a pointer slot are indistinguishable at this point, and one of the pointer
  shapes (a SHARED pycell_new frame cell, bound with the plain binder) must
  NOT be freed here: the frame and every sibling closure still hold it.
  The object block itself is freed by PXXObjRelease, which called us. }
var bo: PBoundFnObj; pv: PVariant; i, top: Integer;
begin
  handled := False;
  if objp = nil then Exit;
  if PBoundFnObj(objp)^.Magic <> @PyBoundFnMagicMarker then Exit;
  handled := True;
  bo := PBoundFnObj(objp);
  top := 19;
  if bo^.NBound > 20 then top := 27;
  for i := 0 to top do
  begin
    if bo^.Bound[i] = 0 then Continue;
    if PyBFGetKind(bo, i) = BK_OBJ then
      PXXObjRelease(Pointer(NativeInt(bo^.Bound[i])))
    else if (PyBFGetKind(bo, i) = BK_VARSLOT) or (PyBFGetKind(bo, i) = BK_STRSLOT) then
    begin
      { a whole variant slot: release what it carries, then the slot }
      pv := PVariant(NativeInt(bo^.Bound[i]));
      pv^ := 0;                     { variant := int releases any payload }
      FreeMem(Pointer(pv));
    end
    else if PyBFGetKind(bo, i) = BK_CELL then
      FreeMem(Pointer(NativeInt(bo^.Bound[i])));
    bo^.Bound[i] := 0;
    PyBFSetKind(bo, i, BK_PLAIN);
  end;
end;

{ Bind a VARIANT capture: variant params travel BY ADDRESS, and the enclosing
  local dies with its frame — so the value is copied into a small heap slot
  that lives as long as the object (leaked with it; markers are few). }
function pyboundfn_bind_var(obj: Pointer; idx: Int64; const v: Variant): Pointer;
var o: PBoundFnObj; pv: PVariant;
begin
  o := PBoundFnObj(obj);
  pv := GetMem(16);   { a Variant slot: 8-byte tag + 8-byte payload }
  PPyRec(pv)^.VType := 0; PPyRec(pv)^.Payload := 0;
  pv^ := v;
  o^.Bound[idx] := Int64(NativeInt(Pointer(pv)));
  PyBFSetKind(o, idx, BK_VARSLOT);
  pyboundfn_bind_var := obj;
end;

{ Bind a `nonlocal` capture as an 8-byte heap cell holding the current value and
  bind its ADDRESS — see the declaration for why nothing else will do. Eight
  bytes regardless of the capture's width: the by-ref store may be a 32-bit
  `mov %eax,(%rcx)` for an inferred int or a full word for an Int64/Double, and
  over-allocating is free here while under-allocating would scribble the next
  heap object. A VARIANT capture keeps pyboundfn_bind_var, whose 16-byte slot is
  already the right shape for a by-address variant. }
function pyboundfn_bind_str(obj: Pointer; idx: Int64; const s: AnsiString): Pointer;
var v: Variant;
begin
  v := s;
  pyboundfn_bind_var(obj, idx, v);
  PyBFSetKind(PBoundFnObj(obj), idx, BK_STRSLOT);
  pyboundfn_bind_str := obj;
end;

function pyboundfn_bind_cell(obj: Pointer; idx: Int64; v: Int64): Pointer;
var o: PBoundFnObj; pc: PInt64;
begin
  o := PBoundFnObj(obj);
  pc := PInt64(GetMem(8));
  pc^ := v;
  o^.Bound[idx] := Int64(NativeInt(Pointer(pc)));
  PyBFSetKind(o, idx, BK_CELL);   { a PRIVATE copy, unlike the shared pycell_new one }
  pyboundfn_bind_cell := obj;
end;

{ See the declaration: the ONE shared cell for a frame local that a nested def
  declares `nonlocal`. Zeroed, because Python's cell starts unbound and the
  enclosing frame's own first assignment is what gives it a value. }
function pycell_new: Pointer;
var pv: PVariant;
begin
  { SIXTEEN bytes, not eight: a variant cell needs a whole {tag, payload} slot,
    and over-allocating for a scalar is free while under-allocating would
    scribble the next heap object. Zeroed exactly as pyboundfn_bind_var zeroes
    its slot — a variant must not start on stale bytes. }
  pv := PVariant(GetMem(16));
  PPyRec(pv)^.VType := 0;
  PPyRec(pv)^.Payload := 0;
  pycell_new := Pointer(pv);
end;

procedure pycell_free_at(pp: Pointer);
var c: Pointer;
begin
  if pp = nil then Exit;
  c := PPointer(pp)^;
  if c = nil then Exit;
  PVariant(c)^ := 0;   { variant := int releases any payload }
  FreeMem(c);
  PPointer(pp)^ := nil;
end;

var
  PyCellMagicMarker: Integer;

type
  TPyOwnedCell = record
    Payload: array[0..1] of Int64;   { the cell itself: tag + payload, or a scalar }
    Magic:   Pointer;                { @PyCellMagicMarker }
    IsVar:   Int64;                  { 1 = Payload is a variant to release }
  end;
  PPyOwnedCell = ^TPyOwnedCell;

function pycell_new_owned(isvar: Int64): Pointer;
var c: PPyOwnedCell;
begin
  { the RAW2 finalize path runs through these hooks; a program may make a cell
    without ever making a closure (a nested def called in place) }
  PXXObjFinalizeHook := @PyObjFinalize;
  PyClosureFinalizeHook := @PyEvalClosureFree;
  PyCallListHook := @pyvar_callv_kw_star;
  c := PPyOwnedCell(PXXObjAllocRaw2(SizeOf(TPyOwnedCell)));
  c^.Payload[0] := 0;
  c^.Payload[1] := 0;
  c^.Magic := @PyCellMagicMarker;
  c^.IsVar := isvar;
  pycell_new_owned := Pointer(c);
end;

{ The cell half of the RAW2 finalize hook, asked LAST -- after the bound-fn and
  closure checks have read their magic at offset 0 -- because a cell's offset
  0 is its payload and only offset 16 identifies it. }
procedure PyOwnedCellFreeIfMine(objp: Pointer; var handled: Boolean);
var c: PPyOwnedCell;
begin
  handled := False;
  if objp = nil then Exit;
  c := PPyOwnedCell(objp);
  if c^.Magic <> @PyCellMagicMarker then Exit;
  handled := True;
  if c^.IsVar <> 0 then PVariant(objp)^ := 0;   { variant := int releases any payload }
  c^.Magic := nil;
end;

{ Call code(a0, bound...). a0 is the ONE user argument — a class/object variant
  yields its instance pointer, an int its value. Missing arities pad upward
  (extra register args are ABI-harmless); a procedure callee's garbage result
  is discarded. }
procedure pycall_value(const cb: Variant; const arg: Variant; withArg: Boolean);
var p: Pointer; f1: TPyCallFn1; f0: TPyCallFn0; vres: Variant;
begin
  vres := pynone;
  if pycallback_is(cb) then
  begin
    if withArg then pycallback_call1(cb, arg) else pycallback_call0(cb);
    Exit;
  end;
  p := Pointer(NativeInt(PPyRec(@cb)^.Payload));
  if p = nil then Exit;
  if pyclosure_is(p) then
  begin
    pyclosure_call_ptr(p, arg);
    Exit;
  end;
  if pyboundfn_is(p) then
  begin
    pyboundfn_call_ptr(p, arg);
    Exit;
  end;
  { a plain compiled def: the value IS its code address }
  if withArg then
  begin
    f1 := TPyCallFn1(p);
    vres := f1(arg);
  end
  else
  begin
    f0 := TPyCallFn0(p);
    vres := f0();     { the parens matter: a bare name is the POINTER, not a call }
  end;
end;

function pyboundfn_call_ptr(objptr: Pointer; const a0: Variant): Integer;
var rvd: Variant;
begin
  rvd := pynone;
  pyboundfn_callv(objptr, a0, rvd);
  pyboundfn_call_ptr := 0;
end;

{ Marshal ONE own argument the way the bridge always has: a variant own param
  travels by address, an object variant yields its instance pointer, None is 0,
  anything else coerces to an integer. Factored out so the multi-argument form
  below cannot drift from the single-argument one. }
function PyBoundFnArgWord(o: PBoundFnObj; const a: Variant; slot: PVariant): Int64;
begin
  if o^.A0Var <> 0 then
  begin
    slot^ := a;
    PyBoundFnArgWord := Int64(NativeInt(Pointer(slot)));
    Exit;
  end;
  case PPyRec(@a)^.VType of
    7: PyBoundFnArgWord := PPyRec(@a)^.Payload;
    0: PyBoundFnArgWord := 0;
  else PyBoundFnArgWord := pyvar_to_int(a);
  end;
end;

function PyBoundFnDefWord(const a: Variant; isvar: Int64; slot: PVariant): Int64;
{ The same conversion as PyBoundFnArgWord, but for an argument overriding a
  DEFAULTED parameter — whose variant-ness is per-slot (it follows the type of
  the captured value the default came from) rather than the object-wide A0Var
  the own parameters share. }
begin
  if isvar <> 0 then
  begin
    slot^ := a;
    PyBoundFnDefWord := Int64(NativeInt(Pointer(slot)));
    Exit;
  end;
  case PPyRec(@a)^.VType of
    7: PyBoundFnDefWord := PPyRec(@a)^.Payload;
    0: PyBoundFnDefWord := 0;
  else PyBoundFnDefWord := pyvar_to_int(a);
  end;
end;

procedure pyboundfn_callvn(objptr: Pointer; const a0, a1, a2: Variant;
                           nargs: Int64; var res: Variant);
{ Every caller position supplied -- the shape a purely POSITIONAL call has, and
  the only shape that existed before keywords could reach this carrier. }
begin
  pyboundfn_callvn_mask(objptr, a0, a1, a2, nargs, -1, res);
end;

procedure PyBoundFnGo(code: Pointer; total: Int64; var p: TPyBfnWords; var rv: Variant);
var
    f0: TBF0; f1: TBF1; f2: TBF2; f3: TBF3; f4: TBF4; f5: TBF5;
    f6: TBF6; f7: TBF7; f8: TBF8; f9: TBF9; f10: TBF10; f11: TBF11;
    f12: TBF12; f13: TBF13; f14: TBF14; f15: TBF15; f16: TBF16; f17: TBF17;
    f18: TBF18; f19: TBF19; f20: TBF20; f21: TBF21; f22: TBF22; f23: TBF23;
    f24: TBF24; f25: TBF25; f26: TBF26; f27: TBF27; f28: TBF28; f29: TBF29;
    f30: TBF30; f31: TBF31; f32: TBF32;
begin
  { EXACT arity only — see the TBF table. Never round up: a call with more
    arguments than the body declares crashes it. }
  case total of
    0: begin f0 := TBF0(code); rv := f0(); end;
    1: begin f1 := TBF1(code); rv := f1(p[0]); end;
    2: begin f2 := TBF2(code); rv := f2(p[0], p[1]); end;
    3: begin f3 := TBF3(code); rv := f3(p[0], p[1], p[2]); end;
    4: begin f4 := TBF4(code); rv := f4(p[0], p[1], p[2], p[3]); end;
    5: begin f5 := TBF5(code); rv := f5(p[0], p[1], p[2], p[3], p[4]); end;
    6: begin f6 := TBF6(code); rv := f6(p[0], p[1], p[2], p[3], p[4], p[5]); end;
    7: begin f7 := TBF7(code); rv := f7(p[0], p[1], p[2], p[3], p[4], p[5], p[6]); end;
    8: begin f8 := TBF8(code); rv := f8(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]); end;
    9: begin f9 := TBF9(code); rv := f9(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]); end;
    10: begin f10 := TBF10(code); rv := f10(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]); end;
    11: begin f11 := TBF11(code); rv := f11(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10]); end;
    12: begin f12 := TBF12(code); rv := f12(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]); end;
    13: begin f13 := TBF13(code); rv := f13(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12]); end;
    14: begin f14 := TBF14(code); rv := f14(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13]); end;
    15: begin f15 := TBF15(code); rv := f15(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14]); end;
    16: begin f16 := TBF16(code); rv := f16(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15]); end;
    17: begin f17 := TBF17(code); rv := f17(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16]); end;
    18: begin f18 := TBF18(code); rv := f18(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17]); end;
    19: begin f19 := TBF19(code); rv := f19(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18]); end;
    20: begin f20 := TBF20(code); rv := f20(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19]); end;
    21: begin f21 := TBF21(code); rv := f21(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20]); end;
    22: begin f22 := TBF22(code); rv := f22(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21]); end;
    23: begin f23 := TBF23(code); rv := f23(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22]); end;
    24: begin f24 := TBF24(code); rv := f24(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23]); end;
    25: begin f25 := TBF25(code); rv := f25(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24]); end;
    26: begin f26 := TBF26(code); rv := f26(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25]); end;
    27: begin f27 := TBF27(code); rv := f27(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25], p[26]); end;
    28: begin f28 := TBF28(code); rv := f28(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25], p[26], p[27]); end;
    29: begin f29 := TBF29(code); rv := f29(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25], p[26], p[27], p[28]); end;
    30: begin f30 := TBF30(code); rv := f30(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25], p[26], p[27], p[28], p[29]); end;
    31: begin f31 := TBF31(code); rv := f31(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25], p[26], p[27], p[28], p[29], p[30]); end;
    32: begin f32 := TBF32(code); rv := f32(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22], p[23], p[24], p[25], p[26], p[27], p[28], p[29], p[30], p[31]); end;
  else
    { unreachable: the frontend refuses a lifted signature past 32 parameters.
      Say so rather than returning None — a silent wrong answer here is how the
      rounded-up call above stayed hidden for so long. }
    raise TypeError.Create('closure call needs ' + pystr_of(total)
      + ' argument slots, past the 32 the runtime bridge can pass');
  end;
end;

procedure PyBoundFnCallLayout(o: PBoundFnObj; var av: TPyBfnArgv; nPos: Integer;
                              more, kwNames, kwVals: TPyList; var res: Variant);
{ A call of a nested def that collects. The positional arguments are av's, or
  more's when there are over eight. Every parameter has the slot it was
  declared in; the captures follow. }
var p: TPyBfnWords; va: array[0..15] of Variant; rv: Variant;
    np, si, ks, lim, i, d, hit: Integer; defs, vars, got: Int64;
    star: TPyList; kwd: TPyDict; kn: AnsiString; b: PInt64; lack: Int64;

  function Word(j: Integer): Int64;
  begin
    if (PyBFGetKind(o, j) = BK_STRSLOT) and (b[j] <> 0) then
      Result := PPyRec(Pointer(NativeInt(b[j])))^.Payload
    else
      Result := b[j];
  end;

  procedure Give(j: Integer; const v: Variant);
  begin
    p[j] := PyBoundFnDefWord(v, (vars shr j) and 1, @va[j]);
    got := got or (Int64(1) shl j);
  end;

begin
  rv := pynone;
  np := (o^.Layout shr 8) and 255;
  defs := (o^.Layout shr 20) and 65535;
  vars := (o^.Layout shr 36) and 65535;
  si := o^.StarIdx;
  ks := PySigKwSlot(o^.Sig);
  if ks >= np then ks := -1;
  b := @o^.Bound[0];
  for i := 0 to 31 do p[i] := 0;
  got := 0;
  lim := np;
  if si >= 0 then lim := si
  else if PySigKwOnlyAt(o^.Sig) >= 0 then lim := PySigKwOnlyAt(o^.Sig)
  else if ks >= 0 then lim := ks;
  if (nPos > lim) and (si < 0) then
  begin
    d := 0;
    for i := 0 to lim - 1 do if (defs shr i) and 1 = 0 then Inc(d);
    PySigKwCheck(o^.Sig, nPos, np, kwNames);
    PySigSurplusOf(o^.Sig, d, lim, nPos);
  end;
  star := nil;
  kwd := nil;
  if si >= 0 then star := TPyList.Create;
  if ks >= 0 then kwd := TPyDict.Create;
  try
    for i := 0 to nPos - 1 do
      if i < lim then
      begin
        if more <> nil then Give(i, more.at(i)) else Give(i, av[i]);
      end
      else if more <> nil then star.append(more.at(i))
      else star.append(av[i]);
    if kwNames <> nil then
      for i := 0 to kwNames.count - 1 do
      begin
        kn := pystr_of(kwNames.at(i));
        hit := PySigFindParam(o^.Sig, kn);
        if (hit < 0) or (hit >= np) or (hit = si) or (hit = ks) then
        begin
          if kwd = nil then
            PySigNoKw(o^.Sig, kn);
          kwd.store(kwNames.at(i), kwVals.at(i));
        end
        else if (got shr hit) and 1 = 1 then
          raise TypeError.Create(PySigWho(o^.Sig) + 'got multiple values for argument ''' + kn + '''')
        else
          Give(hit, kwVals.at(i));
      end;
    d := 0;
    lack := 0;
    for i := 0 to np - 1 do
      if (defs shr i) and 1 = 1 then
      begin
        if (got shr i) and 1 = 0 then p[i] := Word(d);
        Inc(d);
      end
      else if i = si then
      begin
        pylist_mark_tuple(star);
        p[i] := Int64(NativeInt(star));
      end
      else if i = ks then p[i] := Int64(NativeInt(kwd))
      else if (got shr i) and 1 = 0 then lack := lack or (Int64(1) shl i);
    if lack <> 0 then PySigMissing(o^.Sig, lack);
    if np + o^.NBound - d > 32 then
      raise TypeError.Create('closure call needs ' + pystr_of(np + o^.NBound - d)
        + ' argument slots, past the 32 the runtime bridge can pass');
    for i := d to o^.NBound - 1 do p[np + i - d] := Word(i);
    PyBoundFnGo(o^.Code, np + o^.NBound - d, p, rv);
  finally
    if star <> nil then PXXObjRelease(Pointer(star));
    if kwd <> nil then PXXObjRelease(Pointer(kwd));
  end;
  res := rv;
end;

procedure PyBoundFnCallvnMaskBody(objptr: Pointer; var av: TPyBfnArgv;
                                nargs, suppliedMask: Int64; var res: Variant;
                                kwd: TPyDict; more: TPyList);
{ more: all the arguments of a call of more than eight, for a `*args`.
  Call code(own..., bound...). The own arguments come first because that is the
  order the compiled body declares them in — its capture parameters were LIFTED
  onto the end of its own signature by the frontend.

  This used to hardcode one own argument. A closure with none (`def b():`, the
  commonest shape in Python) therefore had a spurious leading argument inserted
  and read every capture one register too far right; a closure with two or three
  had its extra arguments dropped by pyvar_callv2/3 and the captures shifted the
  other way. Only arity 1 lined up
  (bug-nilpy-escaping-closure-captures-unbound-unless-arity-is-one). }
var o: PBoundFnObj; b: PInt64; code: Pointer;
    va: TPyBfnArgv;           { by-address slots for VARIANT own params }
    vd: TPyBfnArgv;           { by-address slots for an OVERRIDDEN variant default }
    dv, si, ks: Int64;
    star: TPyList;
    ownKwd: Boolean;
    p: TPyBfnWords;
    n, i: Integer;
    rv: Variant;
begin
  rv := pynone;
  o := PBoundFnObj(objptr);
  if o^.Layout <> 0 then
  begin
    PyBoundFnCallLayout(o, av, nargs, nil, nil, nil, res);
    Exit;
  end;
  code := o^.Code;
  { the body takes what it declares, not what the caller happened to supply }
  n := o^.NOwn;
  if n > nargs then n := nargs;
  if n > 8 then n := 8;
  for i := 0 to 31 do p[i] := 0;
  { Up to eight own arguments, the widest call a value can receive. This used
    to stop at three (a0..a2 were the only parameters), so a nested def of four
    or more own parameters could not be carried as a value at all and fell back
    to its bare code address, reading its captures as zero
    (bug-n-a-returned-nested-def-reads-zero-for-its-captures-past-arity-three). }
  { ...except the slots a COLLECTOR owns. Every argument from the `*args`
    position on belongs inside the tuple packed below, and the `**kwargs` slot
    holds the dict; converting one of those to a word first is not only wasted
    work but WRONG -- an unannotated own slot converts as a NUMBER, so
    `def wrapper(*args): return fn(*args)` called with a str died with
    "expected a number, got str" before its body ran (an int converted
    silently and was then overwritten, which is why only strings showed it).
    The decorator idiom, broken on any non-numeric argument. }
  si := o^.StarIdx;
  ks := PySigKwSlot(o^.Sig);
  for i := 0 to n - 1 do
    if not (((si >= 0) and (i >= si)) or (i = ks)) then
      p[i] := PyBoundFnArgWord(o, av[i], @va[i]);
  { `lambda *a:` — the own slot at StarIdx is a TPyList, and every argument
    from that position on belongs INSIDE it. The word written there by the
    loop above (the first surplus argument, read as a list pointer) is
    overwritten, which is the whole bug: the body's `len(a)` measured a boxed
    integer. Marked as a tuple, as PyPackStarArgs marks it at a written call
    site, or `print(a)` shows brackets. }
  si := o^.StarIdx;
  star := nil;
  if si >= 0 then
  begin
    star := TPyList.Create;
    if si < nargs then
    begin
      for i := si to nargs - 1 do
        if i <= 7 then star.append(av[i])
        else if more <> nil then star.append(more.at(i));
    end;
    pylist_mark_tuple(star);
    if si <= 31 then p[si] := Int64(NativeInt(star));
  end;
  { `def wrapper(*args, **kwargs)` -- the own slot of a `**kwargs` collector is
    the callee's TPyDict: the keywords no parameter claimed (built by
    PyBoundFnCallKwV), or a fresh empty one for a call with none. Without it
    the slot held whatever the loop above or the capture copy left there, and
    the decorator idiom read its captured `fn` out of `kwargs`
    ("expected a number, got method"), or segfaulted.
    feature-n-a-kwargs-collecting-callee-through-a-callable-value }
  ownKwd := False;
  if (ks >= 0) and (ks < o^.NOwn) and (ks <= 31) then
  begin
    if (si < 0) and (nargs > ks) then
      PySigSurplusOf(o^.Sig, ks, ks, nargs);
    if kwd = nil then
    begin
      kwd := TPyDict.Create;
      ownKwd := True;
    end;
    p[ks] := Int64(NativeInt(kwd));
  end;
  { a body declaring MORE own params than the caller passed still gets a slot
    per parameter -- zeroed, which is what an unsupplied argument reads as }
  n := o^.NOwn;
  if n > 31 then n := 31;
  b := @o^.Bound[0];
  for i := 0 to o^.NBound - 1 do
    if n + i <= 31 then
    begin
      if (PyBFGetKind(o, i) = BK_STRSLOT) and (b[i] <> 0) then
        p[n + i] := PPyRec(Pointer(NativeInt(b[i])))^.Payload   { the str word }
      else
        p[n + i] := b[i];
    end;

  { A DEFAULTED parameter is a bound slot the caller may override. Done after
    the bind copy above, deliberately: the default is written first and the
    supplied argument overwrites it, so "not supplied" needs no sentinel.
    Argument NDefBase+i is the caller-side position of defaulted param i —
    NOT NOwn+i, because a zero-parameter lambda carries a dummy own parameter
    the caller never counts. }
  for i := 0 to o^.NDef - 1 do
    if (o^.NDefBase + i <= 7) and (o^.NDefBase + i < nargs) and (n + i <= 31) and
       ((suppliedMask shr (o^.NDefBase + i)) and 1 = 1) then
    begin
      dv := (o^.DefVarMask shr i) and 1;
      p[n + i] := PyBoundFnDefWord(av[o^.NDefBase + i], dv, @vd[o^.NDefBase + i]);
    end;
  PyBoundFnGo(code, n + o^.NBound, p, rv);
  { the packed tuple's own +1, dropped like the hidden local a written call
    site gets: a body that KEEPS it has retained it by now }
  if star <> nil then PXXObjRelease(Pointer(star));
  if ownKwd then PXXObjRelease(Pointer(kwd));
  res := rv;
end;

{ === THE INVOKER OWNS THE CALLABLE WHILE IT RUNS ===

  A NilPy call through a function VALUE reaches the runtime with the callee
  BORROWED: the bridges take `const cb: Variant` / a raw `objptr`, and the only
  strong reference is wherever the value was read from -- usually an attribute.
  So a body that reassigns THAT attribute drops the last reference to the
  callable that is still on the stack, and everything the callable owns (its
  captured values, its default-argument slots) is freed under the running frame.

  CPython cannot hit this: `w.native(v)` pushes a strong reference before the
  call and holds it until the call returns. These two wrappers are that
  reference. They are the ONE place each road has -- pyboundfn_callvn_mask is
  the funnel every lifted bound-fn (tag 10) invocation passes through, and
  pybound_pair_call_kw the funnel for every {code, recv} pair (tag 8) -- so the
  ownership is stated once per road rather than at the dozen call sites that
  reach them (pyvar_callv0..4, pyvar_callv_kw, pybound_callv0..4,
  pycallback_call0/1, the *_call_ptr field fast paths).

  PXXObjRetain/PXXObjRelease are magic-guarded, so a plain compiled code address
  or a static RTTI blob no-ops through both -- only a real refcounted block is
  touched.

  Found by uforth's ANS core word set: `: WEIRD: CREATE DOES> 1 + DOES> 2 + ;`
  compiles a word whose does-part contains a SECOND DOES>, so running it
  rewrites the very Word.native slot holding the closure that is running, and
  the freed closure took its captured Word with it. It surfaced only when
  fix(N) 293d70509 routed a bare def name in value position through
  PyMakeFuncValueFor: the old road handed back an unmanaged tyPointer, whose
  never-released reference had been masking this since the pair existed.
  regression-test-uforth-core }
procedure pyboundfn_callvn_mask(objptr: Pointer; const a0, a1, a2: Variant;
                                nargs, suppliedMask: Int64; var res: Variant);
var av: TPyBfnArgv; i: Integer;
begin
  av[0] := a0; av[1] := a1; av[2] := a2;
  for i := 3 to 7 do av[i] := pynone;
  PXXObjRetain(objptr);
  try
    PyBoundFnCallvnMaskBody(objptr, av, nargs, suppliedMask, res, nil, nil);
  finally
    PXXObjRelease(objptr);
  end;
end;

{ The funnel with the caller's arguments already in an argv and a supplied mask
  (a keyword call through PyBoundFnCallKwV). Same ownership rule as above.
  kwd is the `**kwargs` dict of the keywords no parameter claimed, or nil. }
procedure pyboundfn_call_argv(objptr: Pointer; var av: TPyBfnArgv;
                              nargs, suppliedMask: Int64; var res: Variant;
                              kwd: TPyDict);
begin
  PXXObjRetain(objptr);
  try
    PyBoundFnCallvnMaskBody(objptr, av, nargs, suppliedMask, res, kwd, nil);
  finally
    PXXObjRelease(objptr);
  end;
end;

{ The same funnel for a call of four to eight arguments, which reach the
  runtime as a TPyList (pyvar_callv4..8). Same ownership rule as above. }
procedure pyboundfn_call_wide(objptr: Pointer; args: TPyList; var res: Variant);
var av: TPyBfnArgv; i, n: Integer;
begin
  n := args.count;
  if (n > 8) and (PBoundFnObj(objptr)^.Layout <> 0) then
  begin
    PXXObjRetain(objptr);
    try
      PyBoundFnCallLayout(PBoundFnObj(objptr), av, n, args, nil, nil, res);
    finally
      PXXObjRelease(objptr);
    end;
    Exit;
  end;
  if (n > 8) and ((PBoundFnObj(objptr)^.StarIdx < 0) or (PBoundFnObj(objptr)^.StarIdx > 8)) then
    raise TypeError.Create('a compiled closure takes at most 8 arguments, got '
      + pystr_of(Int64(n)));
  for i := 0 to 7 do
    if i < n then av[i] := args.at(i) else av[i] := pynone;
  PXXObjRetain(objptr);
  try
    PyBoundFnCallvnMaskBody(objptr, av, n, -1, res, nil, args);
  finally
    PXXObjRelease(objptr);
  end;
end;

procedure pyboundfn_callv(objptr: Pointer; const a0: Variant; var res: Variant);
begin
  pyboundfn_callvn(objptr, a0, pynone, pynone, 1, res);
end;


{ Closure from raw SOURCE (the compiled `lambda` lowering). Tokenizes the body
  text into the closure's own snapshot buffer — the live interpreter state
  (token buffer, cursor, source scanner) is saved and restored, so this is safe
  to call from inside a running EvalPyStmts. BodyPos 0 = the start of the flat
  `return <expr>` statement; ExecSuite's inline form runs it. }
function pyclosure_src_new(const params, srcText: AnsiString): Pointer;
var sKinds: array of Integer; sTexts: array of AnsiString;
    sInts: array of Int64; sFloats: array of Double;
    sTkN, sCur, sPos, sSLen: Integer; sSrc: AnsiString;
    c, i: Integer;
begin
  sKinds := TkKind; sTexts := TkText; sInts := TkInt; sFloats := TkFloat;
  sTkN := TkN; sCur := Cur; sSrc := Src; sPos := Pos; sSLen := SLen;
  Tokenize(srcText);
  c := PyClosureAllocRow;
  { ref-share, not deep-copy — see PyMakeClosure; here Tokenize(srcText) just
    allocated these arrays fresh, so nothing else mutates them }
  Closures[c].Kinds  := TkKind;
  Closures[c].Texts  := TkText;
  Closures[c].Ints   := TkInt;
  Closures[c].Floats := TkFloat;
  Closures[c].NTok := TkN;
  Closures[c].BodyPos := 0;
  Closures[c].Params := params;
  SetLength(Closures[c].CapNames, 0);
  SetLength(Closures[c].CapVals, 0);
  Closures[c].CapN := 0;
  Closures[c].FlatSrc := True;
  Closures[c].ReqN := -1;          { unchecked unless pyclosure_setarity says otherwise }
  Closures[c].TotN := -1;
  TkKind := sKinds; TkText := sTexts; TkInt := sInts; TkFloat := sFloats;
  TkN := sTkN; Cur := sCur; Src := sSrc; Pos := sPos; SLen := sSLen;
  pyclosure_src_new := PyMakeClosureObj(c);
end;

function pyclosure_src_cap(obj: Pointer; const name: AnsiString; const v: Variant): Pointer;
var c, n: Integer;
begin
  c := PClosureObj(obj)^.Cidx;
  n := Closures[c].CapN;
  SetLength(Closures[c].CapNames, n + 1);
  SetLength(Closures[c].CapVals, n + 1);
  Closures[c].CapNames[n] := name;
  Closures[c].CapVals[n] := v;
  Closures[c].CapN := n + 1;
  pyclosure_src_cap := obj;
end;

function pyclosure_setarity(obj: Pointer; req, tot: Int64): Pointer;
{ Declare the closure's legal argument-count range. Chained after
  pyclosure_src_new like the caps are, and emitted ONLY by the lambda lowering
  — a builder that does not call this leaves ReqN = -1 and is never checked. }
var c: Integer;
begin
  pyclosure_setarity := obj;
  if obj = nil then Exit;
  if not pyclosure_is(obj) then Exit;
  c := Integer(PClosureObj(obj)^.Cidx);
  if (c < 0) or (c >= ClosureN) then Exit;
  Closures[c].ReqN := Integer(req);
  Closures[c].TotN := Integer(tot);
end;

{ The argument count `n` is legal for this callable, or it is not our business.
  False ONLY when the callee is a closure that declared a range and n is outside
  it — an unknown or unchecked callee always answers True, so this can never
  turn a working lenient path into a raising one. }
function PyClosureArityBad(o: Pointer; n: Int64; var lo, hi: Int64): Boolean;
var c: Integer;
begin
  PyClosureArityBad := False;
  lo := 0; hi := 0;
  if o = nil then Exit;
  if not pyclosure_is(o) then Exit;
  c := Integer(PClosureObj(o)^.Cidx);
  if (c < 0) or (c >= ClosureN) then Exit;
  if Closures[c].ReqN < 0 then Exit;              { unchecked }
  lo := Closures[c].ReqN;
  hi := Closures[c].TotN;
  PyClosureArityBad := (n < lo) or (n > hi);
end;

function PyBoundFnArityBad(o: Pointer; n: Int64; var lo, hi: Int64): Boolean;
{ The bound-fn twin of PyClosureArityBad. A LIFTED lambda enforced nothing,
  while the pyeval closure handling the same construct raised correctly — so
  `lambda x: x` called with two arguments answered 1 instead of raising, and
  called with none it SEGFAULTED. Which of the two paths a lambda took was
  decided by whether its body happened to contain a call.

  The legal range is NDefBase .. NDefBase + NDef: NDefBase is the caller-side
  index where defaulted params begin, i.e. the count of REQUIRED arguments, and
  each defaulted param widens the range by one. NDefBase < 0 = unchecked, which
  is every bound-fn the lambda lifter did not build. }
var b: PBoundFnObj;
begin
  PyBoundFnArityBad := False;
  lo := 0; hi := 0;
  if o = nil then Exit;
  if not pyboundfn_is(o) then Exit;
  b := PBoundFnObj(o);
  if b^.Layout <> 0 then Exit;                    { PyBoundFnCallLayout counts }
  { a collecting lambda has no upper bound — `lambda *a:` takes anything, and
    a default written after the star is keyword-only, never positional }
  if b^.StarIdx >= 0 then
  begin
    lo := b^.StarIdx;
    hi := lo;
    PyBoundFnArityBad := n < lo;
    Exit;
  end;
  if b^.NDefBase < 0 then Exit;                   { unchecked }
  lo := b^.NDefBase;
  hi := b^.NDefBase + b^.NDef;
  PyBoundFnArityBad := (n < lo) or (n > hi);
end;

procedure PyRaiseArity(n, lo, hi: Int64);
{ CPython's wording is "takes N positional arguments but M were given"; the
  name of the lambda is not available here, so the message names the shape
  instead. TypeError, not a bare Exception, so `except TypeError:` catches it
  the way it does in CPython. }
var want: AnsiString;
begin
  { pystr_of, not IntToStr — a builtin unit has no sysutils. }
  if lo <> hi then
    want := 'from ' + pystr_of(lo) + ' to ' + pystr_of(hi) + ' positional arguments'
  else if lo = 1 then
    want := '1 positional argument'
  else
    want := pystr_of(lo) + ' positional arguments';
  raise TypeError.Create('<lambda>() takes ' + want + ' but '
    + pystr_of(n) + ' were given');
end;

procedure PyBoundFnRaise(o: Pointer; n, lo, hi: Int64);
var lack: Int64; i: Integer;
begin
  if PBoundFnObj(o)^.Sig = nil then PyRaiseArity(n, lo, hi);
  if n > hi then PySigSurplusOf(PBoundFnObj(o)^.Sig, lo, hi, n);
  lack := 0;
  for i := Integer(n) to Integer(lo) - 1 do lack := lack or (Int64(1) shl i);
  PySigMissing(PBoundFnObj(o)^.Sig, lack);
end;

function PyClassRefNewRaw(const cb: Variant): Variant;
{ `cls.__new__(cls)` — ALLOCATE an instance of the class the VT_CLASSREF blob
  names and DO NOT run its constructor. That is exactly what CPython's
  object.__new__ does, and it is the idiom for building an object whose fields
  a classmethod is about to fill itself:

      @classmethod
      def reserve(cls, size, mode=None):
          mesh = cls.__new__(cls)
          mesh.size = size
          return mesh

  The two lines of allocation are PyClassRefNew's own -- size@InstanceSize,
  stamp the blob's VMT -- lifted here rather than copied into a second shape,
  because the ctor half is the ONLY difference between the two and a second
  allocator would be the thing that drifts. PXXAlloc returns a zeroed payload,
  so every field starts at the same zero a NilPy instance is born with; a field
  the method forgets to set reads as 0/nil/'' rather than as garbage, which is
  CPython's behaviour for a __new__'d instance to the extent it has one.

  The refcount convention is PyClassRefNew's, stated there at length: the
  alloc's +1 stays, the slot takes its own.

  lekkerzeilen gfx.py:184 and :234 are the call sites that wanted this;
  Mesh.reserve runs on every tile admission. }
var cls: PClassRTTI; inst: Pointer;
begin
  Result := pynone;
  if PPyRec(@cb)^.VType <> 11 then                { VT_CLASSREF }
    raise TypeError.Create('__new__() argument must be a class, not ' +
                           PyVarTypeNameOf(cb));
  cls := PClassRTTI(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  if cls = nil then Exit;
  inst := PXXObjAlloc(NativeInt(cls^.InstanceSize));
  PPointer(inst)^ := cls^.VMTPtr;
  Result := PyBoxObjNew(inst);
end;

function pynew_raw(const cls: Variant): Variant;
begin
  Result := PyClassRefNewRaw(cls);
end;

{ an __init__ of the program, not the constructor of a built-in exception }
function PyHasOwnInit(c: PClassRTTI): Boolean;
var mi: PMethInfo;
begin
  mi := PyFindMethCI(c, '__init__');
  Result := (mi <> nil) and not (((mi^.Flags and RTTI_METH_FLAG_HASSIG) = 0) and PyRttiIsExc(c));
end;

{ does what `__new__` of cls answered get an __init__? }
function pynew_init(const o, cls: Variant): Boolean;
var c: PClassRTTI; p: Pointer;
begin
  pynew_init := False;
  if (PPyRec(@o)^.VType <> 7) or (PPyRec(@o)^.Payload = 0) then Exit;
  c := GetInstanceRTTI(Pointer(NativeInt(PPyRec(@o)^.Payload)));
  p := Pointer(NativeInt(PPyRec(@cls)^.Payload));
  if not PyHasOwnInit(c) then Exit;
  while (c <> nil) and (Pointer(c) <> p) do c := PClassRTTI(c^.ParentRTTI);
  pynew_init := c <> nil;
end;

function pynew_exc(const cls: Variant; t: TPyList): Variant;
begin
  Result := PyClassRefNewRaw(cls);
  pyexc_init(TObject(NativeInt(PPyRec(@Result)^.Payload)), t);
end;

procedure pynew_excargs(const o, cls: Variant; t: TPyList);
var c: PClassRTTI; p: Pointer;
begin
  if (PPyRec(@o)^.VType <> 7) or (PPyRec(@o)^.Payload = 0) then Exit;
  c := GetInstanceRTTI(Pointer(NativeInt(PPyRec(@o)^.Payload)));
  p := Pointer(NativeInt(PPyRec(@cls)^.Payload));
  if PyHasOwnInit(c) then Exit;
  while (c <> nil) and (Pointer(c) <> p) do c := PClassRTTI(c^.ParentRTTI);
  if c <> nil then pyexc_init(TObject(NativeInt(PPyRec(@o)^.Payload)), t);
end;

type TPxxMake = function(hid: Pointer; const cls: Variant; a: TPyList; k: TPyDict): Variant;

function PyClassMake(mi: PMethInfo; const cb: Variant; kwNames, kwVals: TPyList;
                     nPos: Integer; const av: TPyCtorArgv; kwAll: TPyDict): Variant;
{ construct through _pxx_make, the static method compiler/pysub.inc's PySubNew writes }
var a: TPyList; k: TPyDict; i: Integer; f: TPxxMake;
begin
  a := TPyList.Create;
  a.FKind := PYSEQ_TUPLE;
  for i := 0 to nPos - 1 do a.append(av[i]);
  k := TPyDict.Create;
  if kwNames <> nil then
    for i := 0 to kwNames.count - 1 do k.store(kwNames.at(i), kwVals.at(i));
  if kwAll <> nil then k.update(kwAll);
  f := TPxxMake(mi^.Code);
  Result := f(Pointer(NativeInt(PPyRec(@cb)^.Payload)), cb, a, k);
  PXXObjRelease(Pointer(a));
  PXXObjRelease(Pointer(k));
end;

{ The PYSIG record of a reflected method -- names, ReqN/TotN, defaults -- or
  nil when it has none. It rides as ONE EXTRA WORD after the `arity` kinds and
  `arity` names (RTTI_METH_FLAG_HASSIG); `n` is the user arity, Self excluded. }
function PyMethSig(mi: PMethInfo; n: Integer): Pointer;
var pk: PInt64;
begin
  PyMethSig := nil;
  pk := PInt64(mi^.ParamKinds);
  if (pk = nil) or ((mi^.Flags and RTTI_METH_FLAG_HASSIG) = 0) then Exit;
  PyMethSig := Pointer(NativeInt(pk[2 * (n + 1)]));
end;

function PyRttiIsExc(cls: PClassRTTI): Boolean;
begin
  while (cls <> nil) and (cls^.NamePtr^ <> 'ExceptionBase') do cls := PClassRTTI(cls^.ParentRTTI);
  PyRttiIsExc := cls <> nil;
end;

{ A parameter typed by its default (`items=[]`, `sep=","`) takes an object of that
  class, or a value of that type. An Int64 is one word on a 64-bit target only. }
function PyCtorArgFits(kind: Int64; dp: Pointer; const v: Variant): Boolean;
var d: PPyRec; o: Pointer; t: Int64;
begin
  t := PPyRec(@v)^.VType;
  case kind of
    TK_BOOL: Result := t = 4;
    TK_INT64: Result := (SizeOf(Pointer) = 8) and ((t = 1) or (t = 2));
    TK_ANSISTR: Result := (t = 5) or (t = 6);
  else
    Result := False;
  end;
  if kind <> TK_CLASS then Exit;
  d := PPyRec(dp);
  if (d = nil) or (d^.VType <> 7) or (d^.Payload = 0) or (PPyRec(@v)^.VType <> 7) then Exit;
  o := Pointer(NativeInt(PPyRec(@v)^.Payload));
  if o = nil then Exit;
  Result := GetInstanceRTTI(o) = GetInstanceRTTI(Pointer(NativeInt(d^.Payload)));
end;

{ A constructor through its parameters' addresses: a `const v: Variant` travels as
  the address of the variant on every target, the collectors are pointers. }
procedure PyCtorCallP(code: Pointer; const p: TPyCtorPtrs; n: Integer);
var
  c2: TPyCtorP2;
  c3: TPyCtorP3;
  c4: TPyCtorP4;
  c5: TPyCtorP5;
  c6: TPyCtorP6;
  c7: TPyCtorP7;
  c8: TPyCtorP8;
  c9: TPyCtorP9;
  c10: TPyCtorP10;
  c11: TPyCtorP11;
  c12: TPyCtorP12;
  c13: TPyCtorP13;
  c14: TPyCtorP14;
  c15: TPyCtorP15;
  c16: TPyCtorP16;
  c17: TPyCtorP17;
  c18: TPyCtorP18;
  c19: TPyCtorP19;
  c20: TPyCtorP20;
  c21: TPyCtorP21;
  c22: TPyCtorP22;
  c23: TPyCtorP23;
  c24: TPyCtorP24;
  c25: TPyCtorP25;
  c26: TPyCtorP26;
begin
  case n of
    2: begin c2 := TPyCtorP2(code); c2(p[0], p[1]); end;
    3: begin c3 := TPyCtorP3(code); c3(p[0], p[1], p[2]); end;
    4: begin c4 := TPyCtorP4(code); c4(p[0], p[1], p[2], p[3]); end;
    5: begin c5 := TPyCtorP5(code); c5(p[0], p[1], p[2], p[3], p[4]); end;
    6: begin c6 := TPyCtorP6(code); c6(p[0], p[1], p[2], p[3], p[4], p[5]); end;
    7: begin c7 := TPyCtorP7(code); c7(p[0], p[1], p[2], p[3], p[4], p[5], p[6]); end;
    8: begin c8 := TPyCtorP8(code); c8(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]); end;
    9: begin c9 := TPyCtorP9(code); c9(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]); end;
    10: begin c10 := TPyCtorP10(code); c10(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9]); end;
    11: begin c11 := TPyCtorP11(code); c11(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10]); end;
    12: begin c12 := TPyCtorP12(code); c12(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11]); end;
    13: begin c13 := TPyCtorP13(code); c13(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12]); end;
    14: begin c14 := TPyCtorP14(code); c14(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13]); end;
    15: begin c15 := TPyCtorP15(code); c15(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14]); end;
    16: begin c16 := TPyCtorP16(code); c16(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15]); end;
    17: begin c17 := TPyCtorP17(code); c17(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16]); end;
    18: begin c18 := TPyCtorP18(code); c18(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17]); end;
    19: begin c19 := TPyCtorP19(code); c19(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18]); end;
    20: begin c20 := TPyCtorP20(code); c20(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19]); end;
    21: begin c21 := TPyCtorP21(code); c21(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19], p[20]); end;
    22: begin c22 := TPyCtorP22(code); c22(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21]); end;
    23: begin c23 := TPyCtorP23(code); c23(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22]); end;
    24: begin c24 := TPyCtorP24(code); c24(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22],
        p[23]); end;
    25: begin c25 := TPyCtorP25(code); c25(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22],
        p[23], p[24]); end;
    26: begin c26 := TPyCtorP26(code); c26(p[0], p[1], p[2], p[3],
        p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13],
        p[14], p[15], p[16], p[17], p[18], p[19], p[20], p[21], p[22],
        p[23], p[24], p[25]); end;
  end;
end;

{ `def __init__(self, *args, level=1)`: parameters behind the star. The
  signature of __init__ says where each argument goes. }
function PyCtorBehindStar(cls: PClassRTTI; mi: PMethInfo; nPos: Integer; var av: TPyCtorArgv;
                          kwNames, kwVals: TPyList; var res: Variant): Boolean;
var star, i: Integer; inst: Pointer; l: TPyList; r: Variant;
begin
  Result := False;
  star := Integer((mi^.Flags shr 8) and 255);
  i := Integer(mi^.Arity) - 1;
  if PySigKwSlot(PyMethSig(mi, i)) >= 0 then Dec(i);
  if PySigKwOnlyAt(PyMethSig(mi, Integer(mi^.Arity) - 1)) < 0 then     { a bare star }
    if (star = 0) or (star >= i + 1) then Exit;
  inst := PXXObjAlloc(NativeInt(cls^.InstanceSize));
  PPointer(inst)^ := cls^.VMTPtr;
  l := TPyList.Create;
  for i := 0 to nPos - 1 do l.append(av[i]);
  r := PyBoxObjNew(inst);
  try
    Result := PyMethCallStagedL(inst, mi, l, kwNames, kwVals, res);
    if Result then res := r else res := pynone;
  finally
    l.Free;
  end;
end;

procedure PyClassRefNewV(const cb: Variant; nargs: Integer;
                         var av: TPyCtorArgv; kwd: TPyDict; var res: Variant);
{ kwd: what a `**kw` constructor collects, or nil; released here.
  `cls(args)` where `cls` holds a VT_CLASSREF variant — a NilPy class reached as
  a VALUE. Allocates the DYNAMIC class the blob names (size@InstanceSize), stamps
  its VMT, and runs its `create` through the blob's own method table, so a value
  holding A and one holding B each construct their own class from one call site.

  Why the ctor is reflected rather than dispatched through a VMT slot: a NilPy
  constructor is deliberately given NO virtual slot (pyparser's slot assignment
  excludes isCtor), so there is no slot number two unrelated classes could agree
  on. The RTTI method table already carries every method's name AND code address
  for the host bridge below, which makes the lookup a reuse rather than new
  machinery.

  The ctor MUST have all-Variant parameters — PyClassUsedAsValue widens it for
  exactly this reason. Calling one that was not widened would reinterpret a
  boxed variant as a raw Int64, so a mismatch raises instead: a wrong value here
  is unrecoverable, and the only way to reach it is a compiler bug.

  Result is a var-out parameter, not a function result: the same Variant-fn-
  return NRVO corruption PyClosureCall1 is written around. }
var
  byAddr: Boolean;
  texts: array[0..23] of AnsiString;
  ptrs: TPyCtorPtrs;
  cls: PClassRTTI;
  mi: PMethInfo;
  inst: Pointer;
  pk: PInt64;
  ea: TPyList;
  i, n, starIdx, nFixed: Integer;
  star, coll: TPyList;
  kwIdx: Integer;                { the `**kw` parameter, 1-based like starIdx }
  vd0: TVPrD0; vd1: TVPrD1; vd2: TVPrD2; vd3: TVPrD3; vd4: TVPrD4;
  vp0: TVPr0; vp1: TVPr1; vp2: TVPr2; vp3: TVPr3; vp4: TVPr4;
  vp5: TVPr5; vp6: TVPr6; vp7: TVPr7; vp8: TVPr8;
  vp9: TVPr9; vp10: TVPr10; vp11: TVPr11; vp12: TVPr12;
  vs1: TVPrS1; vs2: TVPrS2; vs3: TVPrS3; vs4: TVPrS4; vs5: TVPrS5; sp1: TSPr1;
  strCtor, filled: Boolean;
  dp: Pointer;
begin
  if (nargs = 3) and (kwd = nil) then
    if PyIsMeta(Pointer(NativeInt(PPyRec(@cb)^.Payload))) then
    begin
      res := pytype_made_by(cb, av[0], av[1], av[2]);
      Exit;
    end;
  res := pynone;
  cls := PClassRTTI(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  if cls = nil then Exit;
  PyAbstractCheck(cls);
  { range through a value }
  if (nargs >= 1) and (nargs <= 3) and (kwd = nil) and (cls^.NamePtr^ = 'TPyRange') then
  begin
    if nargs = 1 then inst := Pointer(pyrange1(pyvar_as_int(av[0])))
    else if nargs = 2 then inst := Pointer(pyrange2(pyvar_as_int(av[0]), pyvar_as_int(av[1])))
    else inst := Pointer(pyrange3(pyvar_as_int(av[0]), pyvar_as_int(av[1]), pyvar_as_int(av[2])));
    PyObjAsVar(TObject(inst), res);
    PXXObjRelease(inst);
    Exit;
  end;
  { collections.deque through a value }
  if (nargs <= 2) and (cls^.NamePtr^ = 'TPyDeque') then
  begin
    if kwd <> nil then
    begin
      if kwd.indexof('maxlen') >= 0 then
      begin
        av[1] := kwd.fetch('maxlen');
        if nargs = 0 then begin ea := TPyList.Create; PyObjAsVar(ea, av[0]); PXXObjRelease(Pointer(ea)); end;
        nargs := 2;
      end;
      PXXObjRelease(Pointer(kwd));
    end;
    if nargs = 0 then inst := Pointer(TPyDeque.Create)
    else if nargs = 1 then inst := Pointer(deque(av[0], pynone))
    else inst := Pointer(deque(av[0], av[1]));
    PyObjAsVar(TObject(inst), res);
    PXXObjRelease(inst);
    Exit;
  end;
  { an enumeration: Color(1) finds the member }
  if (nargs = 1) and (kwd = nil) and (PyFindMethCI(cls, '_enum_call_') <> nil) then
  begin
    ea := TPyList.Create;
    ea.append(av[0]);
    try
      res := pydyn_methl(cb, '_enum_call_', '', ea);
    finally
      ea.Free;
    end;
    Exit;
  end;
  mi := PyFindMethCI(cls, '_pxx_make');
  if mi <> nil then
  begin
    res := PyClassMake(mi, cb, nil, nil, nargs, av, kwd);
    if kwd <> nil then PXXObjRelease(Pointer(kwd));
    Exit;
  end;
  n := 0;
  starIdx := -1;
  kwIdx := 0;
  nFixed := 0;
  star := nil;
  mi := PyFindMethCI(cls, '__init__');
  { a built-in exception, or one that inherits its constructor: args are
    whatever is given }
  if (mi <> nil) and (kwd = nil) and (mi^.Arity = 2) and (mi^.ParamKinds <> nil) and
     ((mi^.Flags and RTTI_METH_FLAG_HASSIG) = 0) and PyRttiIsExc(cls) then
  begin
    inst := PXXObjAlloc(NativeInt(cls^.InstanceSize));
    PPointer(inst)^ := cls^.VMTPtr;
    if PInt64(mi^.ParamKinds)[1] = TK_VARIANT then
    begin
      vp1 := TVPr1(mi^.Code);
      vp1(inst, av[0]);
    end
    else
    begin
      sp1 := TSPr1(mi^.Code);
      if nargs > 0 then sp1(inst, pystr_of(av[0])) else sp1(inst, '');
    end;
    star := TPyList.Create;
    star.FKind := PYSEQ_TUPLE;
    for i := 0 to nargs - 1 do star.append(av[i]);
    pyexc_init(TObject(inst), star);
    PXXObjRelease(Pointer(star));
    PPyRec(@res)^.VType := 7;
    PPyRec(@res)^.Payload := Int64(NativeInt(inst));
    Exit;
  end;
  if (mi <> nil) and (kwd = nil) then
    if PyCtorBehindStar(cls, mi, nargs, av, nil, nil, res) then Exit;
  if mi <> nil then
  begin
    n := Integer(mi^.Arity) - 1;             { user args; index 0 is Self }
    { a `*args` parameter is a PACKED slot, not a pass-through one: the caller
      owes it a TPyList of every surplus argument. Its index rides in the meth
      Flags word (RTTI_METH_STARIDX_SHIFT) because nothing else in the reflected
      signature distinguishes it from an ordinary parameter. }
    starIdx := Integer((mi^.Flags shr 8) and 255) - 1;
    if n > 24 then
      raise TypeError.Create('constructing ' + cls^.NamePtr^ + ' through a '
        + 'class value supports at most 24 constructor parameters');
    kwIdx := PySigKwSlot(PyMethSig(mi, n)) + 1;
    nFixed := n;
    if kwIdx > 0 then Dec(nFixed);
    if starIdx >= 0 then Dec(nFixed);
    if ((kwIdx > 0) and (kwIdx <> n)) or ((starIdx >= 0) and (starIdx <> nFixed + 1)) then
      raise TypeError.Create('constructing ' + cls^.NamePtr^ + ' through a '
        + 'class value: a keyword-only constructor parameter is not supported');
    if nargs < nFixed then
    begin
      { omitted trailing arguments take the ctor's OWN defaults, from its
        signature record -- `self.__class__(a)` against `__init__(self, a, b=2)`
        raised "takes 2 positional arguments but 1 were given".
        bug-n-a-keyword-argument-through-a-class-value-is-refused-at-runtime }
      filled := True;
      for i := nargs to nFixed - 1 do
      begin
        dp := pysig_default_slot(PyMethSig(mi, n), i);
        if dp = nil then filled := False else av[i] := PVariant(dp)^;
      end;
      if not filled then PyRaiseArity(nargs, nFixed, nFixed);
    end
    else if (nargs > nFixed) and (starIdx < 0) then PyRaiseArity(nargs, nFixed, nFixed);
    if starIdx >= 0 then
    begin
      star := TPyList.Create;
      star.FKind := PYSEQ_TUPLE;
      for i := nFixed to nargs - 1 do star.append(av[i]);
    end;
    if (kwIdx > 0) and (kwd = nil) then kwd := TPyDict.Create;
    pk := PInt64(mi^.ParamKinds);
    { `class E(Exception): pass` inherits Exception.Create(const msg:
      AnsiString) — a REAL signature this must marshal to, not a widening the
      frontend forgot. Recognised as its own shape rather than folded into the
      check below, because the check exists to catch exactly the case where the
      frontend DID forget. }
    strCtor := (n = 1) and (starIdx < 0) and (pk <> nil) and (pk[1] = TK_ANSISTR);
    byAddr := False;
    if (pk <> nil) and (not strCtor) then
      for i := 1 to n do
        if (i <= nFixed) and
           PyCtorArgFits(pk[i], pysig_default_slot(PyMethSig(mi, n), i - 1), av[i - 1]) then
          byAddr := True
        else if (pk[i] <> TK_VARIANT) and (i <> starIdx) and (i <> kwIdx) then
          raise TypeError.Create('cannot construct ' + cls^.NamePtr^
            + ' through a class VALUE: its constructor takes '
            + pystr_of(pk[i]) + ' at position ' + pystr_of(Int64(i))
            + ', which this path cannot marshal');
  end;
  inst := PXXObjAlloc(NativeInt(cls^.InstanceSize));
  PPointer(inst)^ := cls^.VMTPtr;            { stamp the dynamic class's VMT }
  if mi <> nil then
  begin
    { through a typed proc VARIABLE, not a cast-and-call — the same shape
      PyHostCall's trampoline uses below. }
    if strCtor then
    begin
      sp1 := TSPr1(mi^.Code);
      sp1(inst, pystr_of(av[0]));
    end
    else if byAddr or (nFixed > 12) or ((nFixed > 4) and ((starIdx >= 0) or (kwIdx > 0))) then
    begin
      ptrs[0] := inst;
      for i := 0 to nFixed - 1 do
        case pk[i + 1] of
          TK_CLASS, TK_BOOL, TK_INT64:
            ptrs[i + 1] := Pointer(NativeInt(PPyRec(@av[i])^.Payload));
          TK_ANSISTR:
            begin
              texts[i] := pystr_of(av[i]);
              ptrs[i + 1] := Pointer(texts[i]);
            end;
        else
          ptrs[i + 1] := @av[i];
        end;
      i := nFixed + 1;
      if starIdx >= 0 then begin ptrs[i] := Pointer(star); Inc(i); end;
      if kwIdx > 0 then begin ptrs[i] := Pointer(kwd); Inc(i); end;
      PyCtorCallP(mi^.Code, ptrs, i);
    end
    else if (starIdx >= 0) and (kwIdx > 0) then
      case nFixed of
        0: begin vd0 := TVPrD0(mi^.Code); vd0(inst, star, kwd); end;
        1: begin vd1 := TVPrD1(mi^.Code); vd1(inst, av[0], star, kwd); end;
        2: begin vd2 := TVPrD2(mi^.Code); vd2(inst, av[0], av[1], star, kwd); end;
        3: begin vd3 := TVPrD3(mi^.Code); vd3(inst, av[0], av[1], av[2], star, kwd); end;
        4: begin vd4 := TVPrD4(mi^.Code); vd4(inst, av[0], av[1], av[2], av[3], star, kwd); end;
      end
    else if (starIdx >= 0) or (kwIdx > 0) then
    begin
      coll := star;
      if kwIdx > 0 then coll := TPyList(Pointer(kwd));
      case nFixed of
        0: begin vs1 := TVPrS1(mi^.Code); vs1(inst, coll); end;
        1: begin vs2 := TVPrS2(mi^.Code); vs2(inst, av[0], coll); end;
        2: begin vs3 := TVPrS3(mi^.Code); vs3(inst, av[0], av[1], coll); end;
        3: begin vs4 := TVPrS4(mi^.Code); vs4(inst, av[0], av[1], av[2], coll); end;
        4: begin vs5 := TVPrS5(mi^.Code); vs5(inst, av[0], av[1], av[2], av[3], coll); end;
      end;
    end
    else
      case n of
        0: begin vp0 := TVPr0(mi^.Code); vp0(inst); end;
        1: begin vp1 := TVPr1(mi^.Code); vp1(inst, av[0]); end;
        2: begin vp2 := TVPr2(mi^.Code); vp2(inst, av[0], av[1]); end;
        3: begin vp3 := TVPr3(mi^.Code); vp3(inst, av[0], av[1], av[2]); end;
        4: begin vp4 := TVPr4(mi^.Code); vp4(inst, av[0], av[1], av[2], av[3]); end;
        5: begin vp5 := TVPr5(mi^.Code); vp5(inst, av[0], av[1], av[2], av[3], av[4]); end;
        6: begin vp6 := TVPr6(mi^.Code); vp6(inst, av[0], av[1], av[2], av[3], av[4], av[5]); end;
        7: begin vp7 := TVPr7(mi^.Code); vp7(inst, av[0], av[1], av[2], av[3], av[4], av[5], av[6]); end;
        8: begin vp8 := TVPr8(mi^.Code); vp8(inst, av[0], av[1], av[2], av[3], av[4], av[5], av[6], av[7]); end;
        9: begin vp9 := TVPr9(mi^.Code); vp9(inst, av[0], av[1], av[2], av[3], av[4], av[5], av[6], av[7], av[8]); end;
        10: begin vp10 := TVPr10(mi^.Code); vp10(inst, av[0], av[1], av[2], av[3], av[4], av[5], av[6], av[7], av[8], av[9]); end;
        11: begin vp11 := TVPr11(mi^.Code); vp11(inst, av[0], av[1], av[2], av[3], av[4], av[5], av[6], av[7], av[8], av[9], av[10]); end;
        12: begin vp12 := TVPr12(mi^.Code); vp12(inst, av[0], av[1], av[2], av[3], av[4], av[5], av[6], av[7], av[8], av[9], av[10], av[11]); end;
      end;
  end;
  { the constructor retained what it kept }
  if star <> nil then PXXObjRelease(Pointer(star));
  if kwd <> nil then PXXObjRelease(Pointer(kwd));
  { create(rc=1) and the slot ADOPTS it, the same as every other fresh-object
    site in this unit (the literal arms below): a second +1 here was never
    dropped, which is how an exec'd body's objects outlived their bindings. }
  res := PyBoxObjNew(inst);
end;

procedure PyClassRefNew(const cb: Variant; nargs: Integer;
                        const a0, a1, a2, a3: Variant; var res: Variant);
var  av: TPyCtorArgv;
begin
  av[0] := a0; av[1] := a1; av[2] := a2; av[3] := a3;
  PyClassRefNewV(cb, nargs, av, nil, res);
end;

{ `cls(x, b=99)` -- a keyword argument to a class reached as a VALUE. Matched
  against the ctor's own parameter names from its signature record, unsupplied
  parameters take its defaults, and the now-positional call goes through
  PyClassRefNew. bug-n-a-keyword-argument-through-a-class-value-is-refused-at-runtime }
procedure PyClassRefNewKwV(const cb: Variant; nPos: Integer;
                          var av: TPyCtorArgv;
                          kwNames, kwVals: TPyList; var res: Variant);
var cls: PClassRTTI; mi: PMethInfo; sig, dp: Pointer;
    n, i, hit, nkw: Integer; supplied: Int64; kn: AnsiString; kwIdx, star: Integer; kwd: TPyDict;
begin
  res := pynone;
  cls := PClassRTTI(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  if cls = nil then Exit;
  PyAbstractCheck(cls);
  if (cls^.NamePtr^ = 'TPyDeque') and (kwNames <> nil) and (kwNames.count > 0) then
  begin
    if nPos < 2 then av[1] := pynone;
    for i := 0 to kwNames.count - 1 do
    begin
      kn := AnsiString(kwNames.at(i));
      if (kn = 'maxlen') and (nPos < 2) then av[1] := kwVals.at(i)
      else if (kn = 'iterable') and (nPos < 1) then av[0] := kwVals.at(i)
      else raise TypeError.Create('deque() got an unexpected keyword argument ''' + kn + '''');
      if kn = 'iterable' then nPos := 1;
    end;
    if nPos = 0 then av[0] := AnsiString('');
    PyClassRefNewV(cb, 2, av, nil, res);
    Exit;
  end;
  mi := PyFindMethCI(cls, '_pxx_make');
  if mi <> nil then
  begin
    res := PyClassMake(mi, cb, kwNames, kwVals, nPos, av, nil);
    Exit;
  end;
  mi := PyFindMethCI(cls, '__init__');
  nkw := 0;
  if kwNames <> nil then nkw := kwNames.count;
  if mi = nil then
  begin
    if nkw > 0 then
      raise TypeError.Create(cls^.NamePtr^ + '() takes no keyword arguments');
    PyClassRefNewV(cb, nPos, av, nil, res);
    Exit;
  end;
  n := Integer(mi^.Arity) - 1;
  if n > 24 then
    raise TypeError.Create('constructing ' + cls^.NamePtr^ + ' through a '
      + 'class value supports at most 24 constructor parameters');
  sig := PyMethSig(mi, n);
  if sig = nil then
    raise TypeError.Create('constructing ' + cls^.NamePtr^ + ' through a '
      + 'class value: its constructor carries no parameter names, so a '
      + 'keyword argument cannot be matched');
  if PyCtorBehindStar(cls, mi, nPos, av, kwNames, kwVals, res) then Exit;
  kwIdx := PySigKwSlot(sig) + 1;
  star := Integer((mi^.Flags shr 8) and 255);
  if kwIdx > 0 then Dec(n);
  if star > 0 then Dec(n);
  if (nPos > n) and (star = 0) then PyRaiseArity(nPos, n, n);
  kwd := nil;
  if kwIdx > 0 then kwd := TPyDict.Create;
  for i := nPos to 23 do av[i] := pynone;
  supplied := 0;
  for i := 0 to nPos - 1 do supplied := supplied or (Int64(1) shl i);
  for i := 0 to nkw - 1 do
  begin
    kn := pystr_of(kwNames.at(i));
    hit := PySigFindParam(sig, kn);
    if ((hit < 0) or (hit >= n)) and (kwd <> nil) then
    begin
      kwd.store(kwNames.at(i), kwVals.at(i));
      Continue;
    end;
    if (hit < 0) or (hit >= n) then
      raise TypeError.Create(cls^.NamePtr^ + '.__init__() got an unexpected '
        + 'keyword argument ''' + kn + '''');
    if (supplied shr hit) and 1 = 1 then
      raise TypeError.Create(cls^.NamePtr^ + '.__init__() got multiple values '
        + 'for argument ''' + kn + '''');
    av[hit] := kwVals.at(i);
    supplied := supplied or (Int64(1) shl hit);
  end;
  for i := 0 to n - 1 do
    if (supplied shr i) and 1 = 0 then
    begin
      dp := pysig_default_slot(sig, i);
      if dp = nil then
        raise TypeError.Create(cls^.NamePtr^ + '.__init__() missing a required '
          + 'argument at position ' + pystr_of(Int64(i + 1)));
      av[i] := PVariant(dp)^;
    end;
  if nPos > n then n := nPos;            { the surplus is the `*args` }
  PyClassRefNewV(cb, n, av, kwd, res);
end;

procedure PyClassRefNewKw(const cb: Variant; nPos: Integer;
                          const a0, a1, a2, a3: Variant;
                          kwNames, kwVals: TPyList; var res: Variant);
var av: TPyCtorArgv;
begin
  av[0] := a0; av[1] := a1; av[2] := a2; av[3] := a3;
  PyClassRefNewKwV(cb, nPos, av, kwNames, kwVals, res);
end;

function PyMakeClosure(fnIdx: Integer): Variant;
var c, i: Integer; r: PPyRec;
begin
  c := PyClosureAllocRow;
  { REFERENCE-share the token arrays instead of deep-copying: a full snapshot
    of the exec source per closure (every `ns["__body__"]` lookup!) was the
    dominant per-call leak in uforth's PYTHON-word path (~20 KB/exec). Safe
    because the tokenization cache never mutates a live buffer in place — on a
    miss the live refs are nilled first and Tokenize allocates fresh arrays
    (see the cache note above). }
  Closures[c].Kinds  := TkKind;
  Closures[c].Texts  := TkText;
  Closures[c].Ints   := TkInt;
  Closures[c].Floats := TkFloat;
  Closures[c].NTok    := TkN;
  Closures[c].BodyPos := FnBodyPos[fnIdx];
  Closures[c].Params  := FnParams[fnIdx];
  Closures[c].Dflt    := FnDflt[fnIdx];
  SetLength(Closures[c].CapNames, LclN);
  SetLength(Closures[c].CapVals, LclN);
  for i := 0 to LclN - 1 do
  begin
    Closures[c].CapNames[i] := LclNames[i];
    Closures[c].CapVals[i]  := LclVals[i];
  end;
  Closures[c].CapN := LclN;
  r := PPyRec(@Result);
  r^.VType   := VT_PYCLOSURE;
  r^.Payload := Int64(NativeInt(PyMakeClosureObj(c)));   { payload = closure-obj pointer }
end;

{ The mapping a caller put in globals as '__builtins__', which then holds all
  the builtin names there are; nil when there is none. None is refused at the
  first lookup, as in CPython. }
function SuppliedBuiltins: TPyDict;
var v: Variant; o: Pointer;
begin
  Result := nil;
  if (EnvG = nil) or (EnvG.indexof('__builtins__') < 0) then Exit;
  v := EnvG.fetch('__builtins__');
  if pyvartag(v) = 0 then
    raise TypeError.Create('''NoneType'' object is not subscriptable');
  if pyvartag(v) <> 7 then Exit;
  o := pyvarobj(v);
  if (o <> nil) and (TObject(o) is TPyDict) then Result := TPyDict(o);
end;

procedure EnvGet(const name: AnsiString; var res: Variant);
var i: Integer; tc: Int64; bd: TPyDict;
begin
  i := LclFind(name);
  if i >= 0 then
    res := LclVals[i]
  { locals dict, THEN globals — Python's order. }
  else if (EnvL <> nil) and (EnvL.indexof(name) >= 0) then
    res := EnvL.fetch(name)
  else if (EnvG <> nil) and (EnvG.indexof(name) >= 0) then
    res := EnvG.fetch(name)
  else
  begin
    tc := -1;
    bd := nil;
    if Executing and (FnFind(name) < 0) then bd := SuppliedBuiltins;
    if bd = nil then tc := PyTypeCode(name)
    else if bd.indexof(name) >= 0 then
    begin
      res := bd.fetch(name);
      Exit;
    end;
    if tc >= 0 then
    begin PPyRec(@res)^.VType := PY_TYPETAG; PPyRec(@res)^.Payload := tc; end
    else if FnFind(name) >= 0 then
      { a nested `def` used as a bare value (no call) — capture it as a closure so
        it survives being stored by a host method and called back later. }
      res := PyMakeClosure(FnFind(name))
    else if not Executing then
      res := MakeNone      { walking a skipped branch — names may be undefined }
    else
    begin
      res := MakeNone;
      raise NameError.Create('name ''' + name + ''' is not defined');
    end;
  end;
end;

procedure ParseExpr(var res: Variant); forward;   { conditional/ternary — lowest }
procedure ParsePower(var res: Variant); forward;  { `**`, tighter than unary minus }
procedure ParseCall(const callee: AnsiString; var res: Variant); forward;
procedure ParseMethodCall(const recv: Variant; const mname: AnsiString;
                          var res: Variant); forward;
procedure CallUserFn(fnIdx: Integer; args: TPyList; var res: Variant); forward;

{ atom, then a postfix chain of `.attr` (field read) and `[index]` (subscript). }
procedure ParsePrimary(var res: Variant);
var
  name, fld: AnsiString;
  recv, idx, elem, hiTmp: Variant;
  li: TPyList;
  dd: TPyDict;
  loVal, hiVal: Int64;
  haveLo: Boolean;
begin
  { ---- targeted module intercepts (import is a no-op statement) ----
    sys.stdout.write(EXPR) / sys.stdout.flush() — the corpus's D. / D.R
    printers. stderr writes are swallowed (matching the compiled side). }
  if (TkKind[Cur] = PK_NAME) and (TkText[Cur] = 'sys') and
     (TkKind[Cur+1] = PK_OP) and (TkText[Cur+1] = '.') then
  begin
    Advance; Advance;                    { sys . }
    name := CurText; Advance;            { stdout / stderr }
    if (CurKind = PK_OP) and (CurText = '.') then Advance;
    fld := CurText; Advance;             { write / flush }
    ExpectOp('(');
    if not IsOp(')') then
    begin
      ParseExpr(recv);
      { STAYS ON STDOUT. This is the implementation of `sys.stdout.write`, not a
        diagnostic: it is the program's own output, and the commit that moved this
        unit's fatal diagnostics to stderr deliberately left it and `print` alone.
        Moving either would redirect every Nil Python program's output and break
        every oracle in the tier. }
      if (fld = 'write') and (name = 'stdout') and Executing then
        write(pystr_of(recv));
    end;
    ExpectOp(')');
    res := MakeNone;
    Exit;
  end;
  { ---- atom ---- }
  if TkKind[Cur] = PK_INT then
  begin res := pyvar_of_int(TkInt[Cur]); Advance; end
  else if TkKind[Cur] = PK_BIGINT then
  begin PyBigLit(TkText[Cur], res); Advance; end
  else if TkKind[Cur] = PK_FLOAT then
  begin res := MakeFloat(TkFloat[Cur]); Advance; end
  else if TkKind[Cur] = PK_BYTES then
  begin
    res := PyBoxObj(Pointer(bytes(TkText[Cur])));   { chars are the byte values }
    Advance;
  end
  else if TkKind[Cur] = PK_STR then
  begin res := MakeStr(TkText[Cur]); Advance; end
  else if IsOp('[') then
  begin
    { list literal }
    Advance;
    li := TPyList.Create;
    while not IsOp(']') do
    begin
      ParseExpr(elem);
      li.append(elem);
      if IsOp(',') then Advance
      else if not IsOp(']') then EvalError('expected , or ] in list literal');
    end;
    ExpectOp(']');
    PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := Int64(Pointer(li));
    { the construction's +1 is the slot's -- see PyBoxObjNew }
  end
  else if IsOp('{') then
  begin
    { dict literal { k: v, ... } or set literal { v, ... } (empty {} -> dict).
      A set is backed by a TPyList, per pylib's set model. }
    Advance;
    if IsOp('}') then
    begin
      Advance;
      dd := TPyDict.Create;
      PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := Int64(Pointer(dd));
      { the construction's +1 is the slot's -- see PyBoxObjNew }
    end
    else
    begin
      ParseExpr(elem);
      if IsOp(':') then
      begin
        { dict }
        Advance; ParseExpr(idx);   { idx = value }
        dd := TPyDict.Create; dd.store(elem, idx);
        while IsOp(',') do
        begin
          Advance;
          if IsOp('}') then Break;
          ParseExpr(elem); ExpectOp(':'); ParseExpr(idx);
          dd.store(elem, idx);
        end;
        ExpectOp('}');
        PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := Int64(Pointer(dd));
        { the construction's +1 is the slot's -- see PyBoxObjNew }
      end
      else
      begin
        { set -> TPyList }
        li := TPyList.Create; li.append(elem);
        while IsOp(',') do
        begin
          Advance;
          if IsOp('}') then Break;
          ParseExpr(elem); li.append(elem);
        end;
        ExpectOp('}');
        PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := Int64(Pointer(li));
        { the construction's +1 is the slot's -- see PyBoxObjNew }
      end;
    end;
  end
  else if TkKind[Cur] = PK_NAME then
  begin
    name := TkText[Cur];
    if name = 'True' then begin Advance; res := pyvar_of_bool(True); end
    else if name = 'False' then begin Advance; res := pyvar_of_bool(False); end
    else if name = 'None' then begin Advance; res := MakeNone; end
    else
    begin
      Advance;
      if IsOp('(') then ParseCall(name, res)
      else EnvGet(name, res);
    end;
  end
  else if IsOp('(') then
  begin
    { `(expr)` is a grouping; `(a, b, ...)` is a tuple. A tuple is backed by a
      TPyList (same VT_OBJECT representation), so membership (`x in (d, 10)`) and
      iteration work — uforth's WORD uses `mem[..] not in (d, 10)`. }
    Advance;
    ParseExpr(res);
    if IsOp(',') then
    begin
      li := TPyList.Create;
      li.append(res);
      while IsOp(',') do
      begin
        Advance;
        if IsOp(')') then Break;   { trailing comma }
        ParseExpr(elem);
        li.append(elem);
      end;
      { …and it must SAY it is a tuple. The backing TPyList is a list by
        default (PYSEQ_LIST is 0), so a tuple built here printed with brackets
        and answered `list` to type(); the compiled lowering stamps the kind via
        pylist_mark_tuple and this path simply never did, which made a tuple's
        display depend on whether its lambda took the interpreted or the lifted
        route (bug-nilpy-a-tuple-returned-from-a-lambda-becomes-a-list). }
      li.FKind := PYSEQ_TUPLE;
      PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := Int64(Pointer(li));
      { the construction's +1 is the slot's -- see PyBoxObjNew }
    end;
    ExpectOp(')');
  end
  else
  begin EvalError('unexpected token in expression: "' + TkText[Cur] + '"'); res := MakeNone; end;

  { ---- postfix chain ---- }
  while IsOp('.') or IsOp('[') do
  begin
    if IsOp('.') then
    begin
      Advance;
      if TkKind[Cur] <> PK_NAME then EvalError('expected attribute name after "."');
      fld := TkText[Cur]; Advance;
      recv := res;
      if IsOp('(') then
        ParseMethodCall(recv, fld, res)
      else if Executing then PyFieldGet(pyvarobj(recv), fld, res)
      else res := MakeNone;
    end
    else
    begin
      { subscript or slice }
      Advance;   { [ }
      recv := res;
      haveLo := False;
      if not IsOp(':') then begin ParseExpr(idx); haveLo := True; end;
      if IsOp(':') then
      begin
        { slice [lo:hi(:step)] — bounds int-coerced, omitted -> PY_SLICE_OMIT }
        loVal := PY_SLICE_OMIT; hiVal := PY_SLICE_OMIT;
        if haveLo then loVal := pyvar_to_int(idx);
        Advance;
        if (not IsOp(']')) and (not IsOp(':')) then
        begin ParseExpr(hiTmp); hiVal := pyvar_to_int(hiTmp); end;
        if IsOp(':') then   { step — parsed and ignored (M2) }
        begin Advance; if not IsOp(']') then ParseExpr(hiTmp); end;
        ExpectOp(']');
        if Executing then res := pyvar_slice(recv, loVal, hiVal) else res := MakeNone;
      end
      else
      begin
        { plain index — keep idx as a Variant so dict string keys work }
        if not haveLo then EvalError('empty subscript');
        ExpectOp(']');
        if Executing then PySubscriptGet(recv, idx, res) else res := MakeNone;
      end;
    end;
  end;
end;

procedure ParseUnary(var res: Variant);
var t: Variant;
begin
  if IsOp('-') then
  begin
    Advance; ParseUnary(t);
    { the branch not taken: its values are None }
    if not Executing then begin res := MakeNone; Exit; end;
    { -a: promo-aware (0 - a) for a bignum — and for Low(Int64), whose plain
      neg wraps to itself while Python yields +2^63 }
    if IsPromoV(t) or (IsIntishV(t) and (PyToI64(t) = Low(Int64))) then
      PromoOp(pyvar_of_int(0), t, 2, res)
    else res := pyneg_v(t);
    Exit;
  end;
  if IsOp('+') then
  begin Advance; ParseUnary(res); Exit; end;
  if IsOp('~') then
  begin
    Advance; ParseUnary(t);
    if not Executing then begin res := MakeNone; Exit; end;
    { ~a = -a - 1; a bignum operand goes through the promo runtime }
    if IsPromoV(t) then
    begin
      PromoOp(pyvar_of_int(-1), t, 2, res);   { -1 - a == ~a }
      Exit;
    end;
    res := pyinvert_v(t);
    Exit;
  end;
  ParsePower(res);
end;

{ `**` — Python's power operator: right-associative, and binding TIGHTER than
  unary minus (`-2 ** 2` is `-(2**2)` = -4, not `(-2)**2`). ParseUnary calls
  here rather than straight to ParsePrimary, and the exponent recurses into
  ParseUnary (not ParsePower) so it can itself start with a unary op
  (`2 ** -1`) while still getting right-associativity for `2 ** 3 ** 2`
  through that same recursion. Mirrors the compiled frontend's `**`
  (pasparser_expr.inc, ParseFactor) which lexes/parses the identical shape and lowers
  to the same pypow_v — this exec()-side grammar was simply missing
  (feature-pyeval-power-operator). }
procedure ParsePower(var res: Variant);
var b: Variant;
begin
  ParsePrimary(res);
  if IsOp('**') then
  begin
    Advance;
    ParseUnary(b);
    if not Executing then res := MakeNone
    else res := pypow_v(res, b);
  end;
end;

procedure ParseMul(var res: Variant);
var a, b, t: Variant;
begin
  ParseUnary(a);
  while IsOp('*') or IsOp('/') or IsOp('//') or IsOp('%') or IsOp('@') do
  begin
    if IsOp('*') then
    begin Advance; ParseUnary(b);
      { skip-mode: names read as None and pymul_v on a mixed pair raises —
        same rule as // below }
      if not Executing then a := MakeNone
      else if IsIntishV(a) and IsIntishV(b) then begin PyIMul(a, b, t); a := t; end
      else if (PPyRec(@a)^.VType = 7) and
              (TObject(Pointer(PPyRec(@a)^.Payload)) is TPyBytes) and IsIntishV(b) then
        { b'..' * n — bytes repetition }
        a := PyBoxObj(Pointer(pybytes_repeat(TPyBytes(pyvarobj(a)), pyvar_to_int(b))))
      else a := pymul_v(a, b); end
    else if IsOp('//') then
    begin Advance; ParseUnary(b);
      { skipping a not-taken/def-skip branch: names read as None(0), so a real
        divide would be 0 div 0 -> runtime error 200. No side effect matters
        here, so just yield None. }
      if not Executing then a := MakeNone
      else if IsIntishV(a) and IsIntishV(b) then begin PyIFloorDiv(a, b, t); a := t; end else a := pyfloordiv_v(a, b); end
    else if IsOp('%') then
    begin Advance; ParseUnary(b);
      if not Executing then a := MakeNone
      else if IsIntishV(a) and IsIntishV(b) then begin PyIMod(a, b, t); a := t; end else a := pymod_v(a, b); end
    else if IsOp('@') then
    begin Advance; ParseUnary(b);
      if not Executing then a := MakeNone
      else begin t := pymatmul_v(a, b); a := t; end; end
    else begin Advance; ParseUnary(b);
      if not Executing then a := MakeNone
      else begin t := pytruediv_v(a, b); a := t; end; end;
  end;
  res := a;
end;

procedure ParseAdd(var res: Variant);
var a, b, t: Variant;
begin
  ParseMul(a);
  while IsOp('+') or IsOp('-') do
  begin
    if IsOp('+') then
    begin Advance; ParseMul(b);
      { skip-mode: names read as None, and pyadd_v('...' + None) raises a
        TypeError out of a branch that is not even taken — the dead
        `raise E('msg: ' + name)` in uforth's tick. Yield None like //. }
      if not Executing then a := MakeNone
      else if IsIntishV(a) and IsIntishV(b) then begin PyIAdd(a, b, t); a := t; end else a := pyadd_v(a, b); end
    else
    begin Advance; ParseMul(b);
      if not Executing then a := MakeNone
      else if IsIntishV(a) and IsIntishV(b) then begin PyISub(a, b, t); a := t; end else a := pysub_v(a, b); end;
  end;
  res := a;
end;

procedure ParseShift(var res: Variant);
var a, b, t: Variant;
begin
  ParseAdd(a);
  while IsOp('<<') or IsOp('>>') do
  begin
    if IsOp('<<') then begin Advance; ParseAdd(b); if Executing then begin PyIShl(a, b, t); a := t; end; end
    else begin Advance; ParseAdd(b); if Executing then begin PyIShr(a, b, t); a := t; end; end;
    if not Executing then a := MakeNone;
  end;
  res := a;
end;

procedure ParseBitAnd(var res: Variant);
var a, b, t: Variant;
begin
  ParseShift(a);
  while IsOp('&') do
  begin Advance; ParseShift(b);
    if not Executing then a := MakeNone
    else if IsIntishV(a) and IsIntishV(b) then begin PyIBitAnd(a, b, t); a := t; end else a := pybitand_v(a, b); end;
  res := a;
end;

procedure ParseBitXor(var res: Variant);
var a, b, t: Variant;
begin
  ParseBitAnd(a);
  while IsOp('^') do
  begin Advance; ParseBitAnd(b);
    if not Executing then a := MakeNone
    else if IsIntishV(a) and IsIntishV(b) then begin PyIBitXor(a, b, t); a := t; end else a := pybitxor_v(a, b); end;
  res := a;
end;

procedure ParseBitOr(var res: Variant);
var a, b, t: Variant;
begin
  ParseBitXor(a);
  while IsOp('|') do
  begin Advance; ParseBitXor(b);
    if not Executing then a := MakeNone
    else if IsIntishV(a) and IsIntishV(b) then begin PyIBitOr(a, b, t); a := t; end else a := pybitor_v(a, b); end;
  res := a;
end;

function PyCmpAhead: Boolean;
begin
  PyCmpAhead := IsOp('<') or IsOp('>') or IsOp('<=') or IsOp('>=')
    or IsOp('==') or IsOp('!=') or IsKw('is') or IsKw('in')
    or (IsKw('not') and (TkKind[Cur+1] = PK_NAME) and (TkText[Cur+1] = 'in'));
end;

procedure ParseCompare(var res: Variant);
var a, b: Variant; ok: Boolean;
begin
  ParseBitOr(a);
  if not PyCmpAhead then begin res := a; Exit; end;
  { Python chains: a < b < c == (a<b) and (b<c). `is`/`is not` are identity
    (value-equality here — sufficient for the `x is None` idiom); `in`/`not in`
    are membership. }
  ok := True;
  while PyCmpAhead do
  begin
    if IsOp('==') then begin Advance; ParseBitOr(b); if Executing then ok := ok and pyeq_v(a, b); end
    else if IsOp('!=') then begin Advance; ParseBitOr(b); if Executing then ok := ok and (not pyeq_v(a, b)); end
    else if IsOp('<') then begin Advance; ParseBitOr(b); if Executing then ok := ok and pylt_v(a, b); end
    else if IsOp('>') then begin Advance; ParseBitOr(b); if Executing then ok := ok and pygt_v(a, b); end
    else if IsOp('<=') then begin Advance; ParseBitOr(b); if Executing then ok := ok and pyle_v(a, b); end
    else if IsOp('>=') then begin Advance; ParseBitOr(b); if Executing then ok := ok and pyge_v(a, b); end
    else if IsKw('is') then
    begin
      Advance;
      if IsKw('not') then begin Advance; ParseBitOr(b); ok := ok and (not PyIsIdentity(a, b)); end
      else begin ParseBitOr(b); ok := ok and PyIsIdentity(a, b); end;
    end
    else if IsKw('in') then
    begin
      { skip-mode: names read as None, which is no container and raises }
      Advance; ParseBitOr(b);
      if Executing then ok := ok and pyvar_contains(b, a);
    end
    else { not in }
    begin
      Advance; Advance; ParseBitOr(b);
      if Executing then ok := ok and (not pyvar_contains(b, a));
    end;
    a := b;
  end;
  res := pyvar_of_bool(ok);
end;

procedure ParseNot(var res: Variant);
var t: Variant;
begin
  if IsKw('not') then
  begin Advance; ParseNot(t); res := pyvar_of_bool(not pyvar_to_bool(t)); Exit; end;
  ParseCompare(res);
end;

procedure ParseAnd(var res: Variant);
var a, b: Variant; sv: Boolean;
begin
  ParseNot(a);
  while IsKw('and') do
  begin
    Advance;
    { SHORT-CIRCUIT via a skip-mode parse of the dead operand — uforth's TO:
      `isinstance(current, tuple) and len(current) == 3` must not evaluate
      len() when current is an int. Value semantics: a and b -> b if a. }
    if Executing and pyvar_to_bool(a) then
    begin
      ParseNot(b);
      a := b;
    end
    else
    begin
      sv := Executing; Executing := False;
      ParseNot(b);
      Executing := sv;
    end;
  end;
  res := a;
end;

procedure ParseOr(var res: Variant);
var a, b: Variant; sv: Boolean;
begin
  ParseAnd(a);
  while IsKw('or') do
  begin
    Advance;
    if Executing and not pyvar_to_bool(a) then
    begin
      ParseAnd(b);
      a := b;
    end
    else
    begin
      sv := Executing; Executing := False;
      ParseAnd(b);
      Executing := sv;
    end;
  end;
  res := a;
end;

{ Is the expression at Cur an `A if C else B`? Looks for its `if` before the
  end of the expression, so that C can run before A. }
function TernaryAhead: Boolean;
var k, depth: Integer;
begin
  Result := False;
  depth := 0;
  k := Cur;
  while k < Length(TkKind) do
  begin
    if TkKind[k] = PK_OP then
    begin
      if (TkText[k] = '(') or (TkText[k] = '[') or (TkText[k] = '{') then Inc(depth)
      else if (TkText[k] = ')') or (TkText[k] = ']') or (TkText[k] = '}') then
      begin
        if depth = 0 then Exit;
        Dec(depth);
      end
      else if (depth = 0) and ((TkText[k] = ',') or (TkText[k] = ':') or (TkText[k] = '=')) then Exit;
    end
    else if TkKind[k] = PK_NAME then
    begin
      if depth = 0 then
      begin
        if TkText[k] = 'if' then begin Result := True; Exit; end;
        if (TkText[k] = 'for') or (TkText[k] = 'else') then Exit;
      end;
    end
    else if (TkKind[k] = PK_EOF) or (TkKind[k] = PK_NL) or (TkKind[k] = PK_INDENT) or
            (TkKind[k] = PK_DEDENT) then Exit;
    Inc(k);
  end;
end;

{ `A if C else B`, the lowest precedence. C runs first, then one of the two; the
  other is only walked over. }
procedure ParseExpr(var res: Variant);
var a, cond: Variant; start, after: Integer; run: Boolean;
begin
  if not (Executing and TernaryAhead) then
  begin
    ParseOr(res);
    if IsKw('if') then
    begin
      { walked over: nothing of it runs }
      Advance;
      ParseOr(cond);
      if not IsKw('else') then EvalError('ternary missing else');
      Advance;
      ParseExpr(a);
    end;
    Exit;
  end;
  start := Cur;
  run := Executing;
  Executing := False;
  ParseOr(a);
  Executing := run;
  if not IsKw('if') then EvalError('invalid syntax');
  Advance;
  ParseOr(cond);
  if not IsKw('else') then EvalError('ternary missing else');
  if pyvar_to_bool(cond) then
  begin
    after := Cur;
    Cur := start;
    ParseOr(a);
    Cur := after;
    Advance;
    Executing := False;
    ParseExpr(cond);
    Executing := run;
    res := a;
  end
  else
  begin
    Advance;
    ParseExpr(res);
  end;
end;

{ ---- builtins ---- }

{ isinstance(value, typeobj). typeobj is a PY_TYPETAG sentinel (payload = the
  type code from PyTypeCode). Maps the value's runtime tag/class to a code and
  compares. }
function PyIsInstance(const v: Variant; const t: Variant): Boolean;
var vt, want: Int64; o: TObject;
begin
  PyIsInstance := False;
  if PPyRec(@t)^.VType <> PY_TYPETAG then Exit;   { second arg was not a type }
  want := PPyRec(@t)^.Payload;
  vt := PPyRec(@v)^.VType;
  if (want = 2) then PyIsInstance := (vt = 1) or (vt = 2)                 { int }
  else if (want = 3) then PyIsInstance := (vt = 3)                        { float }
  else if (want = 4) then PyIsInstance := (vt = 4)                        { bool }
  else if (want = 6) then PyIsInstance := (vt = 6) or (vt = 5)            { str/char }
  else if vt = 7 then
  begin
    o := TObject(Pointer(PPyRec(@v)^.Payload));
    if want = 7 then PyIsInstance := o is TPyBytes
    else if want = 107 then PyIsInstance := o is TPyList
    else if want = 207 then PyIsInstance := o is TPyDict;
  end;
end;

{ hasattr(obj, name): a field or method of that name exists on obj's class.
  Also covers the dynamic-attribute store uforth uses (vm._trans_ptr lazy init). }
function PyHasAttr(const obj: Variant; const name: AnsiString): Boolean;
var cls: PClassRTTI; kind: Int64; p: Pointer;
begin
  PyHasAttr := False;
  { a CLASS held as a value: its attributes live in the bind registry, and its
    METHODS are in the blob it points at (no instance to walk from).
    bug-nilpy-class-attribute-through-a-class-reference-reads-garbage }
  if PPyRec(@obj)^.VType = 11 then
  begin
    cls := PClassRTTI(Pointer(PPyRec(@obj)^.Payload));
    if cls = nil then Exit;
    PyHasAttr := (PyClsAttrSlotOf(Pointer(cls), name, kind) <> nil) or
                 (PyFindMethCI(cls, name) <> nil);
    Exit;
  end;
  if PPyRec(@obj)^.VType <> 7 then Exit;
  cls := GetInstanceRTTI(Pointer(PPyRec(@obj)^.Payload));
  if cls = nil then Exit;
  p := GetFieldPtr(Pointer(PPyRec(@obj)^.Payload), cls, name, kind);
  if p <> nil then begin PyHasAttr := True; Exit; end;
  if PyFindMethCI(cls, name) <> nil then begin PyHasAttr := True; Exit; end;
  PyHasAttr := pydynattr_has(Pointer(PPyRec(@obj)^.Payload), name);
end;

{ range(...) materialised into a TPyList, boxed as a VT_OBJECT variant. }
function pyrange_list(args: TPyList): Variant;
var lo, hi, step, i: Int64; n: Integer; r: TPyList; ro: PPyRec;
begin
  n := args.count;
  if n = 1 then begin lo := 0; hi := pyvar_to_int(args.at(0)); step := 1; end
  else if n = 2 then
    begin lo := pyvar_to_int(args.at(0)); hi := pyvar_to_int(args.at(1)); step := 1; end
  else
    begin lo := pyvar_to_int(args.at(0)); hi := pyvar_to_int(args.at(1));
          step := pyvar_to_int(args.at(2)); end;
  r := TPyList.Create;
  if step > 0 then
  begin i := lo; while i < hi do begin r.append(pyvar_of_int(i)); i := i + step; end; end
  else if step < 0 then
  begin i := lo; while i > hi do begin r.append(pyvar_of_int(i)); i := i + step; end; end;
  ro := PPyRec(@Result); ro^.VType := 7; ro^.Payload := Int64(Pointer(r));
  { the construction's +1 is the slot's -- see PyBoxObjNew }
end;

procedure CallBuiltin(const name: AnsiString; args: TPyList;
                      const endKw, sepKw: AnsiString;
                      haveEnd, haveSep: Boolean; var res: Variant);
var i, nargs: Integer; s, sep, endc: AnsiString; cand, e: Variant; li: TPyList;
begin
  nargs := args.count;
  if name = 'int' then
  begin
    if nargs <> 1 then EvalError('int() expects 1 arg in M1');
    cand := args.at(0);
    { int() of a bignum is identity (stays arbitrary precision); else pyint_v }
    if IsPromoV(cand) then res := cand else res := pyint_v(cand);
    Exit;
  end;
  if (name = 'pycomplex_make') and (nargs = 2) then
  begin
    { `2j`, as the lexer writes it }
    res := PyBoxObjNew(Pointer(pycomplex_make(pyvar_to_float(args.at(0)), pyvar_to_float(args.at(1)))));
    Exit;
  end;
  if name = 'float' then
  begin
    if nargs <> 1 then EvalError('float() expects 1 arg');
    res := MakeFloat(pyvar_to_float(args.at(0))); Exit;
  end;
  if name = 'abs' then
  begin
    if nargs <> 1 then EvalError('abs() expects 1 arg');
    cand := args.at(0);
    if IsPromoV(cand) or (IsIntishV(cand) and (PyToI64(cand) = Low(Int64))) then
    begin
      { promo, or Low(Int64) whose plain abs wraps to itself: 0 - a }
      if PromoCmp(cand, pyvar_of_int(0)) < 0 then PromoOp(pyvar_of_int(0), cand, 2, res)
      else res := cand;
    end
    else res := pyabs_v(cand);
    Exit;
  end;
  if name = 'bool' then
  begin
    if nargs <> 1 then EvalError('bool() expects 1 arg');
    res := pyvar_of_bool(pyvar_to_bool(args.at(0))); Exit;
  end;
  if name = 'len' then
  begin
    if nargs <> 1 then EvalError('len() expects 1 arg');
    res := pyvar_of_int(pylen_v(args.at(0))); Exit;
  end;
  if name = 'ord' then
  begin
    if nargs <> 1 then EvalError('ord() expects 1 arg');
    res := pyvar_of_int(pyord_v(args.at(0))); Exit;
  end;
  if name = 'chr' then
  begin
    if nargs <> 1 then EvalError('chr() expects 1 arg');
    res := MakeStr(pystr_ofchar(Chr(pyvar_to_int(args.at(0)) and $FF))); Exit;
  end;
  if name = 'str' then
  begin
    if nargs <> 1 then EvalError('str() expects 1 arg');
    res := MakeStr(pystr_of(args.at(0))); Exit;
  end;
  if name = 'hex' then
  begin
    if nargs <> 1 then EvalError('hex() expects 1 arg');
    res := MakeStr(hex(pyvar_to_int(args.at(0)))); Exit;
  end;
  if name = '__fmt' then
  begin
    { f-string hole: __fmt(value, 'spec') — see PreprocessFStrings }
    res := MakeStr(pyformat_of(args.at(0), pystr_of(args.at(1)))); Exit;
  end;
  if name = 'isinstance' then
  begin
    res := pyvar_of_bool(PyIsInstance(args.at(0), args.at(1))); Exit;
  end;
  if name = 'repr' then
  begin
    if nargs <> 1 then EvalError('repr() expects 1 arg');
    res := MakeStr(pyvar_repr(args.at(0))); Exit;
  end;
  if (name = 'bytearray') or (name = 'bytes') then
  begin
    { bytearray() / bytearray(n) / bytes(existing) }
    if nargs = 0 then
      { `bytearray(0)`, not the parameterless overload — that overload is gone
        (it made the bare word a complete call; see pybytes_mark_bytearray). It
        also answered a BYTEARRAY-stamped object for a zero-argument `bytes()`
        reached through this reflective route, so `type(bytes()).__name__` said
        bytearray. Split, since the two lines now have to be written anyway.
        bug-n-bytearrays-zero-argument-overload-makes-the-bare-name-a-call }
      if name = 'bytearray' then
        res := PyBoxObj(Pointer(bytearray(0)))
      else
        res := PyBoxObj(Pointer(TPyBytes.Create(0)))
    else
    begin
      cand := args.at(0);
      if PPyRec(@cand)^.VType = 7 then
        res := PyBoxObj(Pointer(bytes(TPyBytes(pyvarobj(cand)))))
      else if PPyRec(@cand)^.VType = 6 then
        { A STRING argument is the byte values of that string, which is exactly
          what ParsePrimary's bytes-LITERAL arm already answers a few hundred
          lines above (`bytes(TkText[Cur])`, "chars are the byte values"). The
          two have to agree, because a bytes literal inside an interpreted
          closure does not reach that arm at all: the closure's snapshot carries
          the literal as a CALL, `b"abcd"` arriving here as bytes('abcd'). With
          no string arm it fell to the int coercion below and raised
          `TypeError: expected a number, got str` -- naming a str the source
          never wrote, from a lambda that only ever contained a literal. That is
          lekkerzeilen's `len(indices or b"")`.
          Accepting a string where CPython wants an encoding is an UPWARD
          divergence and deliberate (see nilpy-semantics-divergences.md): the
          two spellings have already collapsed into one by the time this runs,
          so refusing here would refuse the literal, and the literal is the
          shape real code writes.
          bug-n-a-bytes-literal-in-an-interpreted-closure-is-read-as-a-length }
        res := PyBoxObj(Pointer(bytes(pystr_of(cand))))
      else
        res := PyBoxObj(Pointer(bytearray(pyvar_to_int(cand))));
    end;
    Exit;
  end;
  if name = 'hasattr' then
  begin
    res := pyvar_of_bool(PyHasAttr(args.at(0), pystr_of(args.at(1)))); Exit;
  end;
  if name = 'min' then
  begin
    if nargs < 1 then EvalError('min() needs args');
    cand := args.at(0);
    for i := 1 to nargs - 1 do
    begin e := args.at(i); if pycmp_v(e, cand) < 0 then cand := e; end;
    res := cand; Exit;
  end;
  if name = 'max' then
  begin
    if nargs < 1 then EvalError('max() needs args');
    cand := args.at(0);
    for i := 1 to nargs - 1 do
    begin e := args.at(i); if pycmp_v(e, cand) > 0 then cand := e; end;
    res := cand; Exit;
  end;
  if name = 'list' then
  begin
    { list() -> a fresh empty list; list(xs) -> a shallow copy }
    li := TPyList.Create;
    if nargs > 0 then
    begin
      cand := args.at(0);
      if (PPyRec(@cand)^.VType = 7) and
         (TObject(Pointer(PPyRec(@cand)^.Payload)) is TPyList) then
        li.extend(TPyList(pyvarobj(cand)))
      else if PPyRec(@cand)^.VType = 6 then
      begin
        { list("abc") -> one-character strings, Python's str iteration }
        s := PPyAnsiString(@PPyRec(@cand)^.Payload)^;
        for i := 1 to Length(s) do
          li.append(MakeStr(s[i]));
      end
      else
        EvalError('list(): unsupported argument');
    end;
    res := PyBoxObjNew(Pointer(li));
    Exit;
  end;
  if name = 'reversed' then
  begin
    { reversed(list|str) -> a reversed LIST (materialised) }
    li := TPyList.Create;
    if nargs > 0 then
    begin
      cand := args.at(0);
      if (PPyRec(@cand)^.VType = 7) and
         (TObject(Pointer(PPyRec(@cand)^.Payload)) is TPyList) then
      begin
        for i := TPyList(pyvarobj(cand)).count - 1 downto 0 do
          li.append(TPyList(pyvarobj(cand)).at(i));
      end
      else if PPyRec(@cand)^.VType = 6 then
      begin
        s := PPyAnsiString(@PPyRec(@cand)^.Payload)^;
        for i := Length(s) downto 1 do
          li.append(MakeStr(s[i]));
      end
      else
        EvalError('reversed(): unsupported argument');
    end;
    res := PyBoxObjNew(Pointer(li));
    Exit;
  end;
  if name = 'range' then
  begin
    { range(stop) | range(start,stop) | range(start,stop,step) -> a materialised
      TPyList of ints (correctness-first; a lazy iterator can come later). }
    res := pyrange_list(args);
    Exit;
  end;
  if name = 'print' then
  begin
    s := '';
    if haveSep then sep := sepKw else sep := ' ';
    if haveEnd then endc := endKw else endc := #10;
    for i := 0 to nargs - 1 do
    begin
      if i > 0 then s := s + sep;
      s := s + pystr_of(args.at(i));
    end;
    { STAYS ON STDOUT: this is `print`, the program's output. See the note at
      sys.stdout.write above. }
    write(s); write(endc);
    res := MakeNone; Exit;
  end;
  raise NameError.Create('name ''' + name + ''' is not defined');
  res := MakeNone;
end;

function IsHostName(const name: AnsiString): Boolean;
begin
  IsHostName := (name = 'push') or (name = 'pop')
             or (name = 'fpush') or (name = 'fpop');
end;

{ Is `name` a bound method of the globals? A plain def called `pop`, or no such
  name at all, goes the way of any other call. }
function PyEnvBoundMeth(const name: AnsiString): Boolean;
var v: Variant;
begin
  Result := False;
  if EnvG = nil then Exit;
  if EnvG.indexof(name) < 0 then Exit;
  v := EnvG.fetch(name);
  if pycallback_is(v) then Result := pybound_recv(v) <> nil;
end;

procedure ParseCall(const callee: AnsiString; var res: Variant);
var
  args: TPyList;
  v, vmv: Variant;
  kwname, endKw, sepKw: AnsiString;
  haveEnd, haveSep: Boolean;
  vmobj: Pointer;
  bd: TPyDict;
begin
  ExpectOp('(');
  args := TPyList.Create;
  haveEnd := False; haveSep := False;
  endKw := ''; sepKw := '';
  while not IsOp(')') do
  begin
    { keyword arg?  NAME '=' expr  (but not '==') }
    if (TkKind[Cur] = PK_NAME) and (TkKind[Cur+1] = PK_OP)
       and (TkText[Cur+1] = '=') then
    begin
      kwname := TkText[Cur];
      Advance; Advance;   { name '=' }
      ParseExpr(v);
      if kwname = 'end' then begin endKw := pystr_of(v); haveEnd := True; end
      else if kwname = 'sep' then begin sepKw := pystr_of(v); haveSep := True; end
      else if kwname = 'flush' then { ignore }
      else EvalError('unsupported keyword arg: ' + kwname);
    end
    else
    begin
      ParseExpr(v);
      args.append(v);
    end;
    if IsOp(',') then Advance
    else if not IsOp(')') then EvalError('expected , or ) in call');
  end;
  ExpectOp(')');

  { skipped branch: consume the call but do not dispatch (no side effects) }
  if not Executing then begin res := MakeNone; args.Free; Exit; end;

  { user-defined nested function takes precedence (Python scoping) }
  if FnFind(callee) >= 0 then
  begin CallUserFn(FnFind(callee), args, res); args.Free; Exit; end;

  if IsHostName(callee) and PyEnvBoundMeth(callee) then
  begin
    { The receiver is not a separate "vm" global -- it is already IN the
      bound method `callee` itself resolves to (`env = {"push": b.push}`
      boxes b as push's `recv`). Reading it from a hardcoded "vm" key was
      uforth's own variable name leaking into the general exec() contract:
      any other caller's env (`{"draw": c.draw}`, no "vm" key at all)
      failed every host call with a message naming an identifier it never
      wrote (bug-pyeval-exec-requires-a-globals-key-named-vm). }
    vmv := EnvG.fetch(callee);
    vmobj := pybound_recv(vmv);
    { ParseCall's own loop above REFUSES any keyword it does not know, so a
      host call reached this way never carries an unbound keyword. }
    PyHostCall(vmobj, callee, args, TPyList(nil), res);
    args.Free;
    Exit;
  end;
  { a callable the scope or a namespace holds: a def exec published, or one the
    host passed in. It shadows a builtin, as in Python. }
  if (not haveEnd) and (not haveSep) and
     ((LclFind(callee) >= 0) or
      ((EnvL <> nil) and (EnvL.indexof(callee) >= 0)) or
      ((EnvG <> nil) and (EnvG.indexof(callee) >= 0))) then
  begin
    EnvGet(callee, v);
    res := pyvar_callv_kw_star(v, args, TPyList(nil), TPyList(nil));
    args.Free;
    Exit;
  end;
  bd := SuppliedBuiltins;
  if bd <> nil then
  begin
    if bd.indexof(callee) < 0 then
    begin
      args.Free;
      raise NameError.Create('name ''' + callee + ''' is not defined');
    end;
    { print with sep= or end= keeps the builtin's own path }
    if (not haveEnd) and (not haveSep) then
    begin
      v := bd.fetch(callee);
      res := pyvar_callv_kw_star(v, args, TPyList(nil), TPyList(nil));
      args.Free;
      Exit;
    end;
  end;
  CallBuiltin(callee, args, endKw, sepKw, haveEnd, haveSep, res);
  args.Free;
end;

{ `( expr, ... )` into `args`; a `signed=<bool>` keyword arg (to_bytes/from_bytes)
  is captured into signedKw, other keyword args are ignored (e.g. byteorder is
  positional and consumed as an ordinary arg). }
procedure ParseArgs(args: TPyList; kwNames: TPyList; var signedKw: Boolean);
var v, itv, item: Variant; kw, gname: AnsiString;
    exprStart, endPos, gi, gn: Integer;
    gres, glist: TPyList; go: TObject; gby: TPyBytes; gs: AnsiString;
    gexec: Boolean;
begin
  signedKw := False;
  ExpectOp('(');
  while not IsOp(')') do
  begin
    if (TkKind[Cur] = PK_NAME) and (TkKind[Cur+1] = PK_OP) and (TkText[Cur+1] = '=') then
    begin
      kw := TkText[Cur]; Advance; Advance; ParseExpr(v);
      { `signed=` steers pyint.to_bytes and is consumed out-of-band. Every other
        keyword arg is a host-method kwarg (uforth's `define_word(name,
        native=_w)`): append it positionally. uforth passes kwargs in the
        method's declaration order, and PyHostCall fills any omitted trailing
        params from their per-kind defaults, so positional order is correct. }
      if kw = 'signed' then signedKw := pyvar_to_bool(v)
      else
      begin
        { pad the parallel list up to here FIRST, so every earlier argument is
          marked positional at its own index — then append the two together.
          Padding only at the end would put the '' markers after the names. }
        if kwNames <> nil then
          while kwNames.count < args.count do kwNames.append(MakeStr(''));
        args.append(v);
        if kwNames <> nil then kwNames.append(MakeStr(kw));
      end;
    end
    else
    begin
      { PROBE pass with Executing off: finds the expression's span end without
        evaluating (a genexp's item expr mentions the not-yet-bound loop var).
        Not a genexp -> re-parse for real; genexp -> per-item replays below. }
      exprStart := Cur;
      gexec := Executing;
      Executing := False;
      ParseExpr(v);
      Executing := gexec;
      if not IsKw('for') then
      begin
        Cur := exprStart;
        ParseExpr(v);
      end
      else
      begin
        { GENERATOR EXPRESSION `EXPR for NAME in ITER` — evaluated eagerly to a
          list (`''.join(chr(vm.memory[a+i]) for i in range(u))`, the corpus's
          string builders). The item expression's TOKEN SPAN is re-evaluated
          per element with NAME bound — same replay trick the typing pre-pass
          uses. No `if` filter and one loop variable: honest errors otherwise. }
        Advance;
        if TkKind[Cur] <> PK_NAME then EvalError('genexp: expected a name after for');
        gname := TkText[Cur]; Advance;
        if not IsKw('in') then EvalError('genexp: expected in');
        Advance;
        ParseExpr(itv);
        endPos := Cur;
        if not gexec then
        begin
          { skip-mode (a def registration walk): structure parsed, nothing runs }
          v := MakeNone;
          args.append(v);
          if IsOp(',') then Advance
          else if not IsOp(')') then EvalError('expected , or ) in method call');
          Continue;
        end;
        gres := TPyList.Create;
        if PPyRec(@itv)^.VType = 6 then
        begin
          gs := PPyAnsiString(@PPyRec(@itv)^.Payload)^;
          for gi := 1 to Length(gs) do
          begin
            LclSet(gname, MakeStr(gs[gi]));
            Cur := exprStart; ParseExpr(item);
            gres.append(item);
          end;
        end
        else
        begin
          go := TObject(Pointer(PPyRec(@itv)^.Payload));
          if go is TPyList then
          begin
            glist := TPyList(go); gn := glist.count;
            for gi := 0 to gn - 1 do
            begin
              LclSet(gname, glist.at(gi));
              Cur := exprStart; ParseExpr(item);
              gres.append(item);
            end;
          end
          else if go is TPyBytes then
          begin
            gby := TPyBytes(go); gn := gby.count;
            for gi := 0 to gn - 1 do
            begin
              LclSet(gname, pyvar_of_int(gby.at(gi)));
              Cur := exprStart; ParseExpr(item);
              gres.append(item);
            end;
          end
          else
            EvalError('genexp: unsupported iterable');
        end;
        Cur := endPos;
        PPyRec(@v)^.VType := 7;
        PPyRec(@v)^.Payload := Int64(NativeInt(Pointer(gres)));
        { the construction's +1 is the slot's -- see PyBoxObjNew }
      end;
      args.append(v);
    end;
    if IsOp(',') then Advance
    else if not IsOp(')') then EvalError('expected , or ) in method call');
  end;
  ExpectOp(')');
end;

{ recv.mname(args). Dispatches str / list / bytes / dict methods to pylib; any
  other VT_OBJECT receiver is treated as a reflected HOST object and routed
  through the trampoline (PyHostCall). Method coverage is the corpus subset;
  unsupported names error clearly. }
{ THE `byteorder` ARGUMENT OF int.to_bytes / int.from_bytes, which this unit used to
  drop on the floor. `args.at(idx)` is it when supplied; absent, CPython 3.11+
  defaults to BIG, and so does the compiled intrinsic
  (PyParseByteOrderAndSigned in compiler/pyparser.inc sets bigEnd := True before
  looking). The default mattering is not academic: with the argument OMITTED the
  compiled path answered `1 2` for (258).to_bytes(2) and this one answered `2 1`. }
function PyByteOrderIsBig(args: TPyList; idx: Integer): Boolean;
var s: AnsiString;
begin
  PyByteOrderIsBig := True;
  if (args = nil) or (args.count <= idx) then Exit;
  s := pystr_of(args.at(idx));
  if s = 'little' then PyByteOrderIsBig := False
  else if s = 'big' then PyByteOrderIsBig := True
  else
    { CPython's own wording, so a program matching on the message still matches. }
    raise ValueError.Create('byteorder must be either ''little'' or ''big''');
end;

{ A str method by NAME on already-evaluated arguments: the one dispatcher both
  exec'd code (`s.upper()` in an eval'd body) and a str's bound method held as
  a value (`f = s.upper; f()`, `getattr(s, "split")(",")`) reach. Compiled code
  with a statically known receiver never comes here -- the frontend lowers
  those calls to the pystr_* helper directly. False = not a str method this
  table knows; the caller words the error.
  bug-n-getattr-with-a-literal-method-name-on-a-builtin-container-or-str-is-refused }
function PyStrMethodByName(const s, mname: AnsiString; args: TPyList;
                           var res: Variant): Boolean;
var n, i: Integer; b2: TPyBytes; jl: TPyList;
  function SArg(i: Integer): AnsiString; begin SArg := pystr_need_m(args.at(i), mname, i + 1); end;
  function IArg(k: Integer): Int64; begin IArg := pyvar_as_index(args.at(k)); end;
  function NoneAt(k: Integer): Boolean;
  begin NoneAt := (args.count <= k) or (pyvartag(args.at(k)) = 0); end;
  function Lo: Integer; begin if NoneAt(1) then Lo := 0 else Lo := Integer(IArg(1)); end;
  function Hi: Integer;
  begin
    if NoneAt(2) then Hi := PY_SLICE_OMIT
    else if IArg(2) > PY_SLICE_OMIT then Hi := PY_SLICE_OMIT
    else Hi := Integer(IArg(2));
  end;
  { startswith / endswith: one str or a tuple of them, with bounds }
  function AnyFix(front: Boolean): Boolean;
  var t: AnsiString; k: Integer; l: TPyList; p: AnsiString;
  begin
    t := s;
    AnyFix := False;
    if n >= 2 then
    begin
      if pystr_find_range(s, '', Lo, Hi) < 0 then Exit;     { starts past the end }
      t := pystr_slice(s, Lo, Hi);
    end;
    if pyvartag(args.at(0)) <> 7 then
    begin
      p := SArg(0);
      if front then AnyFix := pystr_startswith(t, p) else AnyFix := pystr_endswith(t, p);
      Exit;
    end;
    if not (TObject(pyvarobj(args.at(0))) is TPyList) then
      raise TypeError.Create(mname + ' first arg must be str or a tuple of str, not ' + pytype_name_v(args.at(0)));
    l := TPyList(pyvarobj(args.at(0)));
    for k := 0 to l.count - 1 do
    begin
      p := pystr_need_m(l.at(k), mname, 1);
      if front then begin if pystr_startswith(t, p) then AnyFix := True; end
      else if pystr_endswith(t, p) then AnyFix := True;
    end;
  end;
begin
  PyStrMethodByName := True;
  n := args.count;
  if mname = 'upper' then res := MakeStr(pystr_upper(s))
  else if mname = 'lower' then res := MakeStr(pystr_lower(s))
  else if mname = 'casefold' then res := MakeStr(pystr_casefold(s))
  else if mname = 'title' then res := MakeStr(pystr_title(s))
  else if mname = 'capitalize' then res := MakeStr(pystr_capitalize(s))
  else if mname = 'swapcase' then res := MakeStr(pystr_swapcase(s))
  else if mname = 'strip' then
  begin
    if NoneAt(0) then res := MakeStr(pystr_strip(s))
    else res := MakeStr(pystr_strip_chars(s, SArg(0)));
  end
  else if mname = 'lstrip' then
  begin
    if NoneAt(0) then res := MakeStr(pystr_lstrip(s))
    else res := MakeStr(pystr_lstrip_chars(s, SArg(0)));
  end
  else if mname = 'rstrip' then
  begin
    if NoneAt(0) then res := MakeStr(pystr_rstrip(s))
    else res := MakeStr(pystr_rstrip_chars(s, SArg(0)));
  end
  else if mname = 'join' then
  begin
    { any iterable; the list made for it goes, the argument's own stays }
    jl := pylist_v(args.at(0));
    res := MakeStr(pystr_join(s, jl));
    if Pointer(jl) <> pyvarobj(args.at(0)) then PXXObjRelease(Pointer(jl));
  end
  else if mname = 'split' then
  begin
    if NoneAt(0) then
    begin
      if n >= 2 then res := PyBoxObjNew(Pointer(pystr_split_ws_max(s, IArg(1))))
      else res := PyBoxObjNew(Pointer(pystr_split_ws(s)));
    end
    else if n >= 2 then res := PyBoxObjNew(Pointer(pystr_split_sep_max(s, SArg(0), IArg(1))))
    else res := PyBoxObjNew(Pointer(pystr_split_sep(s, SArg(0))));
  end
  else if mname = 'rsplit' then
  begin
    if NoneAt(0) then
    begin
      if n >= 2 then res := PyBoxObjNew(Pointer(pystr_rsplit_ws_max(s, IArg(1))))
      else res := PyBoxObjNew(Pointer(pystr_split_ws(s)));
    end
    else if n >= 2 then res := PyBoxObjNew(Pointer(pystr_rsplit_sep_max(s, SArg(0), IArg(1))))
    else res := PyBoxObjNew(Pointer(pystr_split_sep(s, SArg(0))));
  end
  else if mname = 'splitlines' then
  begin
    if n >= 1 then res := PyBoxObjNew(Pointer(pystr_splitlines_n(s, pyvar_to_bool(args.at(0)))))
    else res := PyBoxObjNew(Pointer(pystr_splitlines(s)));
  end
  else if mname = 'partition' then res := PyBoxObjNew(Pointer(pystr_partition(s, SArg(0))))
  else if mname = 'rpartition' then res := PyBoxObjNew(Pointer(pystr_rpartition(s, SArg(0))))
  else if mname = 'replace' then
  begin
    if n >= 3 then res := MakeStr(pystr_replace_n(s, SArg(0), SArg(1), IArg(2)))
    else res := MakeStr(pystr_replace(s, SArg(0), SArg(1)));
  end
  else if mname = 'startswith' then res := pyvar_of_bool(AnyFix(True))
  else if mname = 'endswith' then res := pyvar_of_bool(AnyFix(False))
  else if mname = 'removeprefix' then res := MakeStr(pystr_removeprefix(s, SArg(0)))
  else if mname = 'removesuffix' then res := MakeStr(pystr_removesuffix(s, SArg(0)))
  else if (mname = 'find') or (mname = 'index') then
  begin
    if n >= 2 then i := pystr_find_range(s, SArg(0), Lo, Hi) else i := pystr_find(s, SArg(0));
    if (i < 0) and (mname = 'index') then raise ValueError.Create('substring not found');
    res := pyvar_of_int(i);
  end
  else if (mname = 'rfind') or (mname = 'rindex') then
  begin
    if n >= 2 then i := pystr_rfind_range(s, SArg(0), Lo, Hi) else i := pystr_rfind(s, SArg(0));
    if (i < 0) and (mname = 'rindex') then raise ValueError.Create('substring not found');
    res := pyvar_of_int(i);
  end
  else if mname = 'count' then
  begin
    if n >= 3 then res := pyvar_of_int(pystr_count_from(pystr_slice(s, 0, Hi), SArg(0), Lo))
    else if n >= 2 then res := pyvar_of_int(pystr_count_from(s, SArg(0), Lo))
    else res := pyvar_of_int(pystr_count(s, SArg(0)));
  end
  else if mname = 'ljust' then
  begin
    if n >= 2 then res := MakeStr(pystr_ljust_c(s, IArg(0), SArg(1)))
    else res := MakeStr(pystr_ljust(s, IArg(0)));
  end
  else if mname = 'rjust' then
  begin
    if n >= 2 then res := MakeStr(pystr_rjust_c(s, IArg(0), SArg(1)))
    else res := MakeStr(pystr_rjust(s, IArg(0)));
  end
  else if mname = 'center' then
  begin
    if n >= 2 then res := MakeStr(pystr_center_c(s, IArg(0), SArg(1)))
    else res := MakeStr(pystr_center(s, IArg(0)));
  end
  else if mname = 'zfill' then res := MakeStr(pystr_zfill(s, IArg(0)))
  else if mname = 'expandtabs' then
  begin
    if n >= 1 then res := MakeStr(pystr_expandtabs_n(s, IArg(0)))
    else res := MakeStr(pystr_expandtabs(s));
  end
  else if mname = 'isdigit' then res := pyvar_of_bool(pystr_isdigit(s))
  else if mname = 'isdecimal' then res := pyvar_of_bool(pystr_isdecimal(s))
  else if mname = 'isidentifier' then res := pyvar_of_bool(pystr_isidentifier(s))
  else if mname = 'isprintable' then res := pyvar_of_bool(pystr_isprintable(s))
  else if mname = 'isnumeric' then res := pyvar_of_bool(pystr_isnumeric(s))
  else if mname = 'isalpha' then res := pyvar_of_bool(pystr_isalpha(s))
  else if mname = 'isalnum' then res := pyvar_of_bool(pystr_isalnum(s))
  else if mname = 'isspace' then res := pyvar_of_bool(pystr_isspace(s))
  else if mname = 'isupper' then res := pyvar_of_bool(pystr_isupper(s))
  else if mname = 'islower' then res := pyvar_of_bool(pystr_islower(s))
  else if mname = 'istitle' then res := pyvar_of_bool(pystr_istitle(s))
  else if mname = 'isascii' then res := pyvar_of_bool(pystr_isascii(s))
  else if mname = 'encode' then
  begin
    if n >= 2 then b2 := pystr_encode_enc_err(s, SArg(0), SArg(1))
    else if n >= 1 then b2 := pystr_encode_enc(s, SArg(0)) else b2 := pystr_encode(s);
    res := PyBoxObjNew(Pointer(b2));   { fresh: the slot takes its +1 }
  end
  else if mname = 'translate' then
  begin
    if n <> 1 then raise TypeError.Create('str.translate() takes exactly one argument (' + pystr_of(Int64(n)) + ' given)');
    res := MakeStr(pystr_translate_any(s, args.at(0)));
  end
  else if mname = 'maketrans' then
  begin
    if n = 1 then res := PyBoxObjNew(Pointer(pymaketrans_d(args.at(0))))
    else if n = 2 then res := PyBoxObjNew(Pointer(pystr_maketrans(SArg(0), SArg(1))))
    else res := PyBoxObjNew(Pointer(pystr_maketrans(SArg(0), SArg(1), SArg(2))));
  end
  else if mname = 'format_map' then res := MakeStr(pystr_format_map(s, args.at(0)))
  else
    PyStrMethodByName := PyDunderByName(MakeStr(s), mname, args, res);
end;

{ The arguments of a str method that was called with keywords, in the order of
  its parameters; nil: it takes no keywords. }
function PyStrKwArgs(const mname: AnsiString; args, kwNames: TPyList): TPyList;
var n1, n2, kn: AnsiString; v1, v2: Variant; i, k, top: Integer;
begin
  Result := nil;
  n2 := '';
  if mname = 'encode' then begin n1 := 'encoding'; n2 := 'errors'; v1 := 'utf-8'; v2 := 'strict'; end
  else if (mname = 'split') or (mname = 'rsplit') then
  begin n1 := 'sep'; n2 := 'maxsplit'; v1 := pynone; v2 := -1; end
  else if mname = 'splitlines' then begin n1 := 'keepends'; v1 := False; end
  else if mname = 'expandtabs' then begin n1 := 'tabsize'; v1 := 8; end
  else Exit;
  top := 0;
  for i := 0 to args.count - 1 do
  begin
    kn := '';
    if (kwNames <> nil) and (i < kwNames.count) then kn := pystr_of(kwNames.at(i));
    if kn = '' then k := i + 1
    else if kn = n1 then k := 1
    else if (n2 <> '') and (kn = n2) then k := 2
    else raise TypeError.Create(mname + '() got an unexpected keyword argument ''' + kn + '''');
    if k = 1 then v1 := args.at(i) else v2 := args.at(i);
    if k > top then top := k;
  end;
  Result := TPyList.Create;
  if top >= 1 then Result.append(v1);
  if top >= 2 then Result.append(v2);
end;

{ The method dispatch of ParseMethodCall, on already-parsed arguments, so a
  bound builtin method VALUE (`f = s.upper`, `getattr(s, "upper")`) calls the same
  arms a direct `s.upper()` does. `kwNames` carries one entry per argument, with
  '' for a positional. }
procedure PyEvalMethodOn(const recv: Variant; const mname: AnsiString;
                         args, kwNames: TPyList; signedKw: Boolean;
                         var res: Variant);
var
  o: TObject; li: TPyList; by: TPyBytes;
  s: AnsiString; b2: TPyBytes;
  i: Integer;
  rvt: Int64;
  byRev: TPyBytes;   { the byte-reversed half of a big-endian to_bytes/from_bytes }
  posArgs: TPyList;
begin
    while kwNames.count < args.count do kwNames.append(MakeStr(''));
    rvt := PPyRec(@recv)^.VType;

    { int.to_bytes(length, byteorder, *, signed=…) -> bytes }
    if (rvt = 1) or (rvt = 2) or (rvt = 4) or (rvt = 8193) then
    begin
      if mname = 'to_bytes' then
      begin
        { pyint_to_bytes IS LITTLE-ENDIAN ONLY, and deliberately so: it takes no
          byteorder parameter, and the big-endian half is a separate reversal the
          CALLER composes. The compiled intrinsic does exactly that
          (PyMakeBytesReversed wraps the call node when bigEnd); this arm did not,
          which is why `(5).to_bytes(2, "big")` answered `5 0` here and `0 5` when
          compiled, and why "little" passed for the wrong reason. }
        by := pyint_to_bytes_v(recv, pyvar_to_int(args.at(0)), signedKw);
        if PyByteOrderIsBig(args, 1) then
        begin
          byRev := pybytes_reversed(by);
          { The little-endian intermediate is referenced by nothing -- it was
            created a statement ago and never boxed, so no slot holds its +1 and
            freeing it here is the only thing that can. }
          by.Free;
          by := byRev;
        end;
        res := PyBoxObjNew(Pointer(by));   { fresh: the slot takes its +1 }
        Exit;
      end;
      if mname = 'bit_length' then res := pyvar_of_int(pyint_bit_length(recv))
      else if mname = 'bit_count' then res := pyvar_of_int(pyint_bit_count(recv))
      else if mname = 'is_integer' then res := pyvar_of_bool(True)
      else if mname = 'conjugate' then
      begin
        if rvt = 8193 then res := recv else res := pyvar_of_int(pyvar_to_int(recv));
      end
      else if mname = 'as_integer_ratio' then
        res := PyBoxObjNew(Pointer(pyint_as_integer_ratio(recv)))
      else
        if not PyDunderByName(recv, mname, args, res) then EvalError('int method not supported: ' + mname);
      Exit;
    end;

    { float methods -- a bound float method held as a value reaches here too }
    if rvt = 3 then
    begin
      if mname = 'is_integer' then res := pyvar_of_bool(pyfloat_is_integer(pyvar_to_float(recv)))
      else if mname = 'conjugate' then res := MakeFloat(pyvar_to_float(recv))
      else if mname = 'hex' then res := MakeStr(pyfloat_hex(pyvar_to_float(recv)))
      else if mname = 'as_integer_ratio' then
        res := PyBoxObjNew(Pointer(pyfloat_as_integer_ratio(pyvar_to_float(recv))))
      else
        if (mname = 'fromhex') and (args.count = 1) then res := MakeFloat(pyfloat_fromhex(pystr_of(args.at(0))))
        else if not PyDunderByName(recv, mname, args, res) then EvalError('float method not supported: ' + mname);
      Exit;
    end;

    { int.from_bytes(bytes, byteorder, *, signed=…) — a static method on the int
      type object (a PY_TYPETAG sentinel). }
    if rvt = PY_TYPETAG then
    begin
      if (PPyRec(@recv)^.Payload = 2) and (mname = 'from_bytes') then
      begin
        { Same defect, same shape, and the report that started this named only
          to_bytes: from_bytes read `b"\x01\x02"` as 513 here against 258 compiled
          and 258 in CPython. pyint_from_bytes is little-endian only for the same
          deliberate reason, and the compiled intrinsic reverses its INPUT rather
          than its output (PyParseFromBytes). A round trip inside eval() was
          therefore self-consistent and wrong against every other producer, which
          is the one shape a to_bytes-then-from_bytes fixture would not catch. }
        if PyByteOrderIsBig(args, 1) then
        begin
          byRev := pybytes_reversed(TPyBytes(pyvarobj(args.at(0))));
          res := pyint_from_bytes_v(byRev, signedKw);
          { byRev is ours alone: the caller's bytes are untouched and this copy was
            never boxed, so nothing else will release it. }
          byRev.Free;
        end
        else
          res := pyint_from_bytes_v(TPyBytes(pyvarobj(args.at(0))), signedKw);
        Exit;
      end;
      EvalError('type method not supported: ' + mname);
    end;

    { string methods -- the by-name table PyStrMethodByName also serves a str's
      bound method held as a value }
    if rvt = 6 then
    begin
      posArgs := nil;
      if kwNames <> nil then
        for i := 0 to kwNames.count - 1 do
          if pystr_of(kwNames.at(i)) <> '' then
          begin
            posArgs := PyStrKwArgs(mname, args, kwNames);
            Break;
          end;
      if posArgs <> nil then
      begin
        PyStrMethodByName(PAnsiString(@PPyRec(@recv)^.Payload)^, mname, posArgs, res);
        PXXObjRelease(Pointer(posArgs));
        Exit;
      end;
      if not PyStrMethodByName(PAnsiString(@PPyRec(@recv)^.Payload)^, mname, args, res) then
        EvalError('str method not supported: ' + mname);
      Exit;
    end;

    if PPyRec(@recv)^.VType = 7 then
    begin
      o := TObject(Pointer(PPyRec(@recv)^.Payload));
      if o is TPyList then
      begin
        li := TPyList(o);
        if mname = 'append' then begin li.append(args.at(0)); res := MakeNone; end
        else if mname = 'insert' then
          begin li.insert(pyidx_of(pyvar_as_int(args.at(0))), args.at(1)); res := MakeNone; end
        else if mname = 'pop' then
        begin
          if args.count = 0 then res := li.pop
          else res := li.pop(pyidx_of(pyvar_as_int(args.at(0))));
        end
        else if mname = 'clear' then begin li.clear; res := MakeNone; end
        { any iterable, as the static call takes it (TPyList.extend's Variant
          overload): an unchecked TPyList cast read a range or a cursor as a
          list -- `ys.extend(range(2))` on a variant receiver appended nothing,
          and a generator argument segfaulted }
        else if mname = 'extend' then
          begin li.extend(args.at(0)); res := MakeNone; end
        else
          EvalError('list method not supported: ' + mname);
        Exit;
      end;
      if o is TPyBytes then
      begin
        by := TPyBytes(o);
        if mname = 'append' then begin by.append(pyvar_to_int(args.at(0))); res := MakeNone; end
        else if mname = 'decode' then
        begin
          if args.count = 0 then res := MakeStr(by.decode('utf-8'))
          else res := MakeStr(by.decode(pystr_of(args.at(0))));
        end
        else if mname = 'extend' then
          begin by.extend(TPyBytes(pyvarobj(args.at(0)))); res := MakeNone; end
        else
          EvalError('bytes method not supported: ' + mname);
        Exit;
      end;
      { otherwise: a reflected host object (vm) — dispatch through the trampoline }
      try
        PyHostCall(Pointer(PPyRec(@recv)^.Payload), mname, args, kwNames, res);
      except
        { A leftover debugging probe wrote the method name, the receiver's type and
          every argument's type to StdErr here on EVERY failed reflected call, in
          ordinary release builds -- so a program whose own output is data got
          somebody's debugging mixed into its stderr, with no way to switch it off.
          It is deleted. What is left is a pure re-raise, which is all the frame
          ever did besides printing: deleting Writes that PRECEDE a `raise` cannot
          change control flow, which is why this needed no full tier.

          The frame is now redundant and could go with the Writes. Removing an
          exception frame from a builtin is a codegen change rather than a deletion,
          so it is not this commit's claim and is left to someone measuring more
          than a quick gate. }
        on E: Exception do
          raise;
      end;
      Exit;
    end;

    EvalError('cannot call method ' + mname + ' on this value');
end;

procedure ParseMethodCall(const recv: Variant; const mname: AnsiString;
                          var res: Variant);
var
  args: TPyList;
  kwNames: TPyList;
  signedKw: Boolean;
begin
  args := TPyList.Create;
  kwNames := TPyList.Create;
  { BOTH lists are this call's and die with it, on every exit: `args` was never
    freed and `kwNames` only on two of the paths, so each method call from exec'd
    code (uforth: every `out.append(..)` in a PYTHON word) left them behind. }
  try
    ParseArgs(args, kwNames, signedKw);
    { trailing positionals get their '' markers here — see the pad in ParseArgs }
    while kwNames.count < args.count do kwNames.append(MakeStr(''));
    if not Executing then begin res := MakeNone; Exit; end;
    PyEvalMethodOn(recv, mname, args, kwNames, signedKw, res);
  finally
    args.Free;
    kwNames.Free;
  end;
end;

{ ---- statements ---- }

procedure SkipSeparators;
begin
  while IsOp(';') or (CurKind = PK_NL) do Advance;
end;

procedure ExecStatement; forward;

{ Execute (or, if `doEval` is False, merely skip) the suite that follows a `:`.
  A suite is either INLINE — simple statements to end of line — or a BLOCK:
  NEWLINE INDENT statement+ DEDENT. Skipping walks the same grammar with
  Executing off so the token cursor lands past the suite either way. }
procedure ExecSuite(doEval: Boolean);
var saved: Boolean;
begin
  saved := Executing;
  Executing := saved and doEval;
  if CurKind = PK_NL then
  begin
    { block form }
    while CurKind = PK_NL do Advance;
    if CurKind <> PK_INDENT then
    begin Executing := saved; EvalError('expected an indented block'); end;
    Advance;   { INDENT }
    while (CurKind <> PK_DEDENT) and (CurKind <> PK_EOF) do
    begin
      if BreakFlag or ReturnFlag then
      begin
        { unwinding a loop or function: fast-skip the rest with eval off }
        Executing := False;
      end;
      ExecStatement;
      SkipSeparators;
    end;
    if CurKind = PK_DEDENT then Advance;
  end
  else
  begin
    { inline form: simple statements until newline / dedent / eof }
    while (CurKind <> PK_NL) and (CurKind <> PK_DEDENT) and (CurKind <> PK_EOF) do
    begin
      if BreakFlag or ReturnFlag then Executing := False;
      ExecStatement;
      while IsOp(';') do Advance;
    end;
  end;
  Executing := saved;
end;

procedure ExecIf;
var cond: Variant; done: Boolean;
begin
  Advance;   { if }
  ParseExpr(cond);
  ExpectOp(':');
  done := Executing and pyvar_to_bool(cond);
  ExecSuite(done);
  while IsKw('elif') do
  begin
    Advance;
    ParseExpr(cond);
    ExpectOp(':');
    if (not done) and Executing and pyvar_to_bool(cond) then
    begin ExecSuite(True); done := True; end
    else
      ExecSuite(False);
  end;
  if IsKw('else') then
  begin
    Advance; ExpectOp(':');
    ExecSuite(Executing and (not done));
  end;
end;

procedure ExecWhile;
var cond: Variant; condPos: Integer; guard: Int64;
begin
  Advance;   { while }
  condPos := Cur;
  guard := 0;
  while True do
  begin
    Cur := condPos;
    ParseExpr(cond);
    ExpectOp(':');
    if Executing and pyvar_to_bool(cond) then
    begin
      ExecSuite(True);
      if ReturnFlag then Break;   { unwind to the function frame }
      if BreakFlag then begin BreakFlag := False; Break; end;
      guard := guard + 1;
      if guard > 100000000 then EvalError('while: iteration guard tripped');
    end
    else
    begin
      ExecSuite(False);   { skip body once to advance past it }
      Break;
    end;
  end;
end;

procedure ExecFor;
var
  varName: AnsiString;
  iter: Variant;
  lst: TPyList;
  bodyPos, i, n: Integer;
begin
  Advance;   { for }
  if CurKind <> PK_NAME then EvalError('for: expected a loop variable');
  varName := TkText[Cur]; Advance;
  if not IsKw('in') then EvalError('for: expected "in"');
  Advance;
  ParseExpr(iter);
  ExpectOp(':');
  bodyPos := Cur;
  if not Executing then begin ExecSuite(False); Exit; end;
  if PPyRec(@iter)^.VType <> 7 then
    EvalError('for: M1/M2 iterate over a list/range only');
  lst := TPyList(Pointer(PPyRec(@iter)^.Payload));
  n := lst.count;
  if n = 0 then begin ExecSuite(False); Exit; end;
  for i := 0 to n - 1 do
  begin
    LclSet(varName, lst.at(i));
    Cur := bodyPos;
    ExecSuite(True);
    if ReturnFlag then Exit;   { unwind to the function frame }
    if BreakFlag then begin BreakFlag := False; Exit; end;
  end;
  { after the last real iteration Cur is already past the suite }
end;

function IsAssignOp(const s: AnsiString): Boolean;
begin
  IsAssignOp := (s = '=') or (s = '+=') or (s = '-=') or (s = '*=')
    or (s = '//=') or (s = '%=') or (s = '&=') or (s = '|=') or (s = '^=')
    or (s = '<<=') or (s = '>>=');
end;

{ Token-only scan: does a NAME (.attr | [expr])* chain from Cur end at an assign
  op? Decides assignment vs expression statement without evaluating anything. }
function AssignmentAhead: Boolean;
var p, depth: Integer;
begin
  AssignmentAhead := False;
  p := Cur;
  if TkKind[p] <> PK_NAME then Exit;
  p := p + 1;
  while True do
  begin
    if (TkKind[p] = PK_OP) and (TkText[p] = '.') then
    begin
      p := p + 1;
      if TkKind[p] <> PK_NAME then Exit;
      p := p + 1;
    end
    else if (TkKind[p] = PK_OP) and (TkText[p] = '[') then
    begin
      depth := 1; p := p + 1;
      while (depth > 0) and (TkKind[p] <> PK_EOF) do
      begin
        if (TkKind[p] = PK_OP) and (TkText[p] = '[') then depth := depth + 1
        else if (TkKind[p] = PK_OP) and (TkText[p] = ']') then depth := depth - 1;
        p := p + 1;
      end;
    end
    else
      Break;
  end;
  AssignmentAhead := (TkKind[p] = PK_OP) and IsAssignOp(TkText[p]);
end;

{ Assignment to a local, an attribute (obj.field), or a subscript
  (container[index]) — plain and augmented. The receiver chain is walked and
  intermediate steps read normally; only the final step is the lvalue. }
procedure DoAssignment;
var
  base, aug, fld: AnsiString;
  recv, idx, rhs, curV, v, tcont, tindex, hiTmp: Variant;
  tkind: Integer;   { 0 local, 1 attribute, 2 subscript, 3 slice }
  tname: AnsiString;
  tobj: Pointer;
  tlo, thi: Int64;
  isSlice, haveIdx: Boolean;
begin
  base := TkText[Cur]; Advance;
  tkind := 0; tname := base; tobj := nil;
  if IsOp('.') or IsOp('[') then
  begin
    EnvGet(base, recv);
    while True do
    begin
      if IsOp('.') then
      begin
        Advance;
        fld := TkText[Cur]; Advance;
        if (TkKind[Cur] = PK_OP) and IsAssignOp(TkText[Cur]) then
        begin tkind := 1; tobj := pyvarobj(recv); tname := fld; Break; end;
        if Executing then PyFieldGet(pyvarobj(recv), fld, recv) else recv := MakeNone;
      end
      else if IsOp('[') then
      begin
        Advance;
        isSlice := False; haveIdx := False; tlo := PY_SLICE_OMIT; thi := PY_SLICE_OMIT;
        if not IsOp(':') then begin ParseExpr(idx); haveIdx := True; end;
        if IsOp(':') then
        begin
          isSlice := True;
          if haveIdx then tlo := pyvar_to_int(idx);
          Advance;
          if (not IsOp(']')) and (not IsOp(':')) then begin ParseExpr(hiTmp); thi := pyvar_to_int(hiTmp); end;
          if IsOp(':') then begin Advance; if not IsOp(']') then ParseExpr(hiTmp); end;
        end;
        ExpectOp(']');
        if (TkKind[Cur] = PK_OP) and IsAssignOp(TkText[Cur]) then
        begin
          if isSlice then begin tkind := 3; tcont := recv; end
          else begin tkind := 2; tcont := recv; tindex := idx; end;
          Break;
        end;
        if Executing then
        begin
          if isSlice then recv := pyvar_slice(recv, tlo, thi)
          else PySubscriptGet(recv, idx, recv);
        end
        else recv := MakeNone;
      end
      else
        EvalError('invalid assignment target');
    end;
  end;

  aug := TkText[Cur]; Advance;
  ParseExpr(rhs);
  if not Executing then Exit;

  if aug <> '=' then
  begin
    if tkind = 3 then EvalError('augmented slice assignment not supported');
  end;

  if aug = '=' then v := rhs
  else
  begin
    if tkind = 0 then EnvGet(tname, curV)
    else if tkind = 1 then PyFieldGet(tobj, tname, curV)
    else PySubscriptGet(tcont, tindex, curV);
    { promo-aware for the int-ish operators (the double-cell re-sign step
      `lo -= 0x10000000000000000` is an augassign with a bignum RHS) }
    if aug = '+=' then
    begin if IsIntishV(curV) and IsIntishV(rhs) then PyIAdd(curV, rhs, v) else v := pyadd_v(curV, rhs); end
    else if aug = '-=' then
    begin if IsIntishV(curV) and IsIntishV(rhs) then PyISub(curV, rhs, v) else v := pysub_v(curV, rhs); end
    else if aug = '*=' then
    begin if IsIntishV(curV) and IsIntishV(rhs) then PyIMul(curV, rhs, v) else v := pymul_v(curV, rhs); end
    else if aug = '//=' then
    begin if IsIntishV(curV) and IsIntishV(rhs) then PyIFloorDiv(curV, rhs, v) else v := pyfloordiv_v(curV, rhs); end
    else if aug = '%=' then
    begin if IsIntishV(curV) and IsIntishV(rhs) then PyIMod(curV, rhs, v) else v := pymod_v(curV, rhs); end
    else if aug = '&=' then
    begin if IsIntishV(curV) and IsIntishV(rhs) then PyIBitAnd(curV, rhs, v) else v := pybitand_v(curV, rhs); end
    else if aug = '|=' then v := pybitor_v(curV, rhs)
    else if aug = '^=' then v := pybitxor_v(curV, rhs)
    else if aug = '<<=' then PyIShl(curV, rhs, v)
    else PyIShr(curV, rhs, v);
  end;

  if tkind = 0 then LclSet(tname, v)
  else if tkind = 1 then PyFieldSet(tobj, tname, v)
  else if tkind = 2 then PySubscriptSet(tcont, tindex, v)
  else PySliceSet(tcont, tlo, thi, v);
end;

{ del NAME | del container[index] (chains supported; final step deleted). }
procedure ExecDel;
var base, fld: AnsiString; recv, idx: Variant;
begin
  Advance;   { del }
  if CurKind <> PK_NAME then EvalError('del: expected a target');
  base := TkText[Cur]; Advance;
  if not (IsOp('.') or IsOp('[')) then
  begin
    if Executing then LclDelete(base);
    Exit;
  end;
  EnvGet(base, recv);
  while True do
  begin
    if IsOp('.') then
    begin
      Advance; fld := TkText[Cur]; Advance;
      if Executing then PyFieldGet(pyvarobj(recv), fld, recv) else recv := MakeNone;
    end
    else if IsOp('[') then
    begin
      Advance; ParseExpr(idx); ExpectOp(']');
      if not (IsOp('.') or IsOp('[')) then
      begin
        if Executing then PyDelSubscript(recv, idx);
        Exit;
      end;
      if Executing then PySubscriptGet(recv, idx, recv) else recv := MakeNone;
    end
    else
      EvalError('del: invalid target');
  end;
end;

{ raise ExcName('message') | raise ExcName | raise. The exception class name is
  consumed as a bare identifier (it is not a defined value); the first call
  argument, if any, is the message. Propagated by halting with a diagnostic —
  catchable try/except is a later milestone. }
procedure ExecRaise;
var excName, msg: AnsiString; args: TPyList; v: Variant; sk: Boolean;
begin
  Advance;   { raise }
  msg := '';
  if CurKind = PK_NAME then
  begin
    excName := TkText[Cur]; Advance;
    if IsOp('(') then
    begin
      args := TPyList.Create;
      ParseArgs(args, TPyList(nil), sk);   { a raise's argument list has no keywords to bind }
      if args.count > 0 then begin v := args.at(0); msg := pystr_of(v); end;
    end;
  end
  else
    excName := 'Exception';
  { THE STREAM MOVED; THE HALT DID NOT, AND THAT IS NOT AN OVERSIGHT. This site
    looks exactly like the other fifteen fatal diagnostics -- a writeln and a
    Halt(1) -- and it is not the same kind of thing. A Nil Python `raise` arrives
    here, so replacing this Halt with a real raise IS implementing catchable
    try/except for this frontend, which is the milestone the comment at the top of
    this procedure defers. Anyone taking this on as "the last of the sixteen" will
    find that out halfway in. Named in the LOGBOOK as its own item. }
  if Executing then
  begin
    writeln(StdErr, 'pyeval: ', excName, ': ', msg);
    Halt(1);
  end;
end;

{ def name(p1, p2, ...): SUITE — registers the function and skips its body. }
procedure ExecDef;
var name, params, pname: AnsiString; bodyPos: Integer; dv, dfl: Variant;
begin
  dfl := 0;
  Advance;   { def }
  if CurKind <> PK_NAME then EvalError('def: expected a name');
  name := TkText[Cur]; Advance;
  ExpectOp('(');
  params := '';
  while not IsOp(')') do
  begin
    if CurKind <> PK_NAME then EvalError('def: expected a parameter name');
    pname := TkText[Cur]; Advance;
    if IsOp('=') then
    begin
      { `def _const(v, _lo=lo):` — a DEFAULT, evaluated once, now }
      Advance;
      ParseExpr(dv);
      if PPyRec(@dfl)^.VType <> 7 then dfl := PyBoxObjNew(Pointer(TPyList.Create));
      TPyList(pyvarobj(dfl)).append(dv);
      pname := pname + '=';
    end;
    if params <> '' then params := params + ',';
    params := params + pname;
    if IsOp(',') then Advance
    else if not IsOp(')') then EvalError('def: expected , or ) in params');
  end;
  ExpectOp(')');
  ExpectOp(':');
  bodyPos := Cur;
  if Executing then FnRegister(name, bodyPos, params, dfl);
  ExecSuite(False);   { skip the body — it runs on call }
end;

procedure ExecStatement;
var t: TPyList;
   v: Variant; nm: AnsiString;
begin
  StmtWasCompound := False;
  { compound statements (self-terminating at DEDENT). Set the flag AFTER the call
    returns — the nested statements inside the block reset it. }
  if IsKw('if') then begin ExecIf; StmtWasCompound := True; Exit; end;
  if IsKw('while') then begin ExecWhile; StmtWasCompound := True; Exit; end;
  if IsKw('for') then begin ExecFor; StmtWasCompound := True; Exit; end;
  if IsKw('def') then begin ExecDef; StmtWasCompound := True; Exit; end;
  if IsKw('del') then begin ExecDel; Exit; end;
  if IsKw('raise') then begin ExecRaise; Exit; end;
  if IsKw('break') then begin Advance; if Executing then BreakFlag := True; Exit; end;
  if IsKw('return') then
  begin
    Advance;
    if (CurKind = PK_NL) or (CurKind = PK_EOF) or (CurKind = PK_DEDENT) or IsOp(';') then
      v := MakeNone
    else
    begin
      ParseExpr(v);
      if IsOp(',') then               { return a, b }
      begin
        t := TPyList.Create;
        t.FKind := PYSEQ_TUPLE;
        t.append(v);
        while IsOp(',') do
        begin
          Advance;
          if (CurKind = PK_NL) or (CurKind = PK_EOF) or (CurKind = PK_DEDENT) or IsOp(';') then Break;
          ParseExpr(v);
          t.append(v);
        end;
        v := PyBoxObjNew(Pointer(t));
      end;
    end;
    if Executing then begin ReturnValue := v; ReturnFlag := True; end;
    Exit;
  end;
  if IsKw('pass') then begin Advance; Exit; end;
  if IsKw('from') and Executing then
    EvalError('from ... import inside exec() is not supported; import it in the' +
              ' program and pass what the code needs in the namespace dict');
  if IsKw('import') then
  begin
    { `import sys` is served by the sys.stdout intercept, and a name the
      namespace already holds needs nothing. Any other module has to be handed
      in: said here, where the program asked for it, and not as an undefined
      name further on, or never.
      bug-n-an-import-inside-exec-is-silently-skipped-and-execution-continues }
    Advance;
    while CurKind = PK_NAME do
    begin
      nm := CurText;
      Advance;
      while IsOp('.') do begin Advance; Advance; end;
      if IsKw('as') then begin Advance; nm := CurText; Advance; end
      else if nm = 'sys' then nm := '';
      if Executing and (nm <> '') and (LclFind(nm) < 0) and
         not ((EnvL <> nil) and (EnvL.indexof(nm) >= 0)) and
         not ((EnvG <> nil) and (EnvG.indexof(nm) >= 0)) then
        EvalError('import of ' + nm + ' inside exec() is not supported; import it in the' +
                  ' program and pass what the code needs in the namespace dict');
      if IsOp(',') then Advance;
    end;
    Exit;
  end;
  if IsKw('continue') or IsKw('elif') or IsKw('else') then
    EvalError('statement "' + CurText + '" is not supported yet');

  if (TkKind[Cur] = PK_NAME) and AssignmentAhead then
  begin DoAssignment; Exit; end;

  { expression statement (e.g. push(x), pop()) — value discarded }
  ParseExpr(v);
end;

{ Bind `params` (FnParams' spelling) in the current scope. Without a default and
  without an argument: keep what a capture gave the name, else None. }
procedure BindParams(const params: AnsiString; const dflt: Variant; args: TPyList);
var i, ai, di, plen: Integer; pname: AnsiString; hasD: Boolean;
begin
  plen := Length(params); ai := 0; di := 0; pname := ''; hasD := False; i := 1;
  while i <= plen + 1 do
  begin
    if (i > plen) or (params[i] = ',') then
    begin
      if pname <> '' then
      begin
        if ai < args.count then LclSet(pname, args.at(ai))
        else if hasD then LclSet(pname, TPyList(pyvarobj(dflt)).at(di))
        else if LclFind(pname) < 0 then LclSet(pname, MakeNone);
        if hasD then di := di + 1;
        ai := ai + 1; pname := ''; hasD := False;
      end;
    end
    else if params[i] = '=' then hasD := True
    else pname := pname + params[i];
    i := i + 1;
  end;
end;

{ Call a nested `def` function: fresh local scope bound to the params, body run
  from its recorded token position, `return` value captured. The caller's scope,
  cursor, and return state are saved and restored so calls nest and re-enter. }
procedure CallUserFn(fnIdx: Integer; args: TPyList; var res: Variant);
var
  savedNames: array of AnsiString;
  savedVals:  array of Variant;
  savedN, savedCur, i: Integer;
  savedRF: Boolean;
  savedRV: Variant;
begin
  { save the caller frame }
  savedN := LclN;
  SetLength(savedNames, LclN); SetLength(savedVals, LclN);
  for i := 0 to LclN - 1 do begin savedNames[i] := LclNames[i]; savedVals[i] := LclVals[i]; end;
  savedCur := Cur; savedRF := ReturnFlag; savedRV := ReturnValue;

  { fresh scope + bind params positionally }
  LclN := 0;
  BindParams(FnParams[fnIdx], FnDflt[fnIdx], args);

  { run the body }
  ReturnFlag := False; ReturnValue := MakeNone;
  Cur := FnBodyPos[fnIdx];
  ExecSuite(True);
  res := ReturnValue;

  { restore the caller frame }
  ReturnFlag := savedRF; ReturnValue := savedRV;
  Cur := savedCur;
  LclN := savedN;
  if Length(LclNames) < savedN then SetLength(LclNames, savedN);
  if Length(LclVals) < savedN then SetLength(LclVals, savedN);
  for i := 0 to savedN - 1 do begin LclNames[i] := savedNames[i]; LclVals[i] := savedVals[i]; end;
end;

{ Run a captured closure (PyMakeClosure) with `args`. The whole interpreter state
  is swapped to the closure's snapshot — its own token buffer, a fresh scope
  holding the captured free vars plus the bound params, and the body cursor — then
  fully restored, so a closure can run while another EvalPyStmts / closure is on
  the stack (a native PYTHON word may call another). }
procedure PyClosureInvoke(cidx: Integer; args: TPyList; var res: Variant);
var
  sKinds:  array of Integer;   sTexts: array of AnsiString;
  sInts:   array of Int64;     sFloats: array of Double;
  sTkN, sCur, sLclN, sFnN, i: Integer;
  sLclNames: array of AnsiString; sLclVals: array of Variant;
  sFnName:  array of AnsiString;   sFnBodyPos: array of Integer;
  sFnParams: array of AnsiString;  sFnDflt: array of Variant;
  sEnvG, sEnvL: TPyDict;
  sRF, sExec, sBreak: Boolean; sRV: Variant;

  { on the way out of a raise too: the frame below is still running }
  procedure RestoreCaller;
  var i: Integer;
  begin
    TkKind := sKinds; TkText := sTexts; TkInt := sInts; TkFloat := sFloats;
    TkN := sTkN; Cur := sCur;
    FnN := sFnN;
    if Length(FnName) < sFnN then
    begin SetLength(FnName, sFnN); SetLength(FnBodyPos, sFnN); SetLength(FnParams, sFnN); SetLength(FnDflt, sFnN); end;
    for i := 0 to sFnN - 1 do
    begin FnName[i] := sFnName[i]; FnBodyPos[i] := sFnBodyPos[i]; FnParams[i] := sFnParams[i]; FnDflt[i] := sFnDflt[i]; end;
    LclN := sLclN;
    if Length(LclNames) < sLclN then begin SetLength(LclNames, sLclN); SetLength(LclVals, sLclN); end;
    for i := 0 to sLclN - 1 do begin LclNames[i] := sLclNames[i]; LclVals[i] := sLclVals[i]; end;
    ReturnFlag := sRF; ReturnValue := sRV; Executing := sExec; BreakFlag := sBreak;
    EnvG := sEnvG; EnvL := sEnvL;
  end;

begin
  { save caller interpreter state }
  sKinds := TkKind; sTexts := TkText; sInts := TkInt; sFloats := TkFloat;
  sTkN := TkN; sCur := Cur; sLclN := LclN; sFnN := FnN;
  SetLength(sLclNames, LclN); SetLength(sLclVals, LclN);
  for i := 0 to LclN - 1 do begin sLclNames[i] := LclNames[i]; sLclVals[i] := LclVals[i]; end;
  SetLength(sFnName, FnN); SetLength(sFnBodyPos, FnN); SetLength(sFnParams, FnN);
  SetLength(sFnDflt, FnN);
  for i := 0 to FnN - 1 do
  begin sFnName[i] := FnName[i]; sFnBodyPos[i] := FnBodyPos[i]; sFnParams[i] := FnParams[i]; sFnDflt[i] := FnDflt[i]; end;
  sEnvG := EnvG; sEnvL := EnvL;
  sRF := ReturnFlag; sRV := ReturnValue; sExec := Executing; sBreak := BreakFlag;

  { install the closure's snapshot token buffer }
  TkKind := Closures[cidx].Kinds; TkText := Closures[cidx].Texts;
  TkInt  := Closures[cidx].Ints;  TkFloat := Closures[cidx].Floats;
  TkN := Closures[cidx].NTok;

  { fresh scope: captured free vars first, params second (params shadow) }
  LclN := 0; FnN := 0;
  for i := 0 to Closures[cidx].CapN - 1 do
    LclSet(Closures[cidx].CapNames[i], Closures[cidx].CapVals[i]);
  BindParams(Closures[cidx].Params, Closures[cidx].Dflt, args);
  if PPyRec(@Closures[cidx].Globals)^.VType = 7 then
  begin
    EnvG := TPyDict(pyvarobj(Closures[cidx].Globals));
    EnvL := nil;
  end;

  Executing := True; BreakFlag := False;
  ReturnFlag := False; ReturnValue := MakeNone;
  Cur := Closures[cidx].BodyPos;
  try
  if Closures[cidx].FlatSrc then
  begin
    { source-built closure: flat statements at indent 0 until EOF }
    SkipSeparators;
    while (CurKind <> PK_EOF) and not ReturnFlag do
    begin
      ExecStatement;
      SkipSeparators;
    end;
  end
  else
    ExecSuite(True);
  except
    on E: Exception do
    begin
      RestoreCaller;
      raise;
    end;
  end;
  res := ReturnValue;

  RestoreCaller;
end;

{ ONE dispatcher for `<variant>(args)`, keeping the result. The four shapes a
  NilPy callable value can have — a {code, recv} pair (tag 8), a pyeval closure
  object, a lifted bound-fn object, and a plain compiled code address — are told
  apart HERE, at run time, instead of by guessing the tag at compile time. The
  var-out calls into Result sidestep the Variant-fn-return NRVO corruption, the
  same reason PyClosureCall1 is written that way.

  A closure object may arrive either as a tag-9 variant or as a bare payload
  pointer (a lambda bound to a name), so both are probed. }
function PyCallableObj(const cb: Variant): Pointer;
{ The callable OBJECT a variant carries, or nil when the payload is a plain code
  address (or nothing at all). }
begin
  PyCallableObj := nil;
  if PPyRec(@cb)^.Payload = 0 then Exit;
  PyCallableObj := Pointer(NativeInt(PPyRec(@cb)^.Payload));
  if pyclosure_is(PyCallableObj) or pyboundfn_is(PyCallableObj) then Exit;
  PyCallableObj := nil;
end;

procedure PyNotCallable(const cb: Variant);
{ The callee guard: raise TypeError for a value that cannot possibly be code,
  instead of jumping to its payload and dumping core
  (bug-nilpy-calling-a-non-callable-segfaults).

  An ALLOW-LIST, not a refusal list, and that inversion is the whole point of
  feature-nilpy-a-callable-value-needs-its-own-variant-tag. It USED to be a
  refusal list because it had to be: a plain def's code address boxed as
  VT_INT64 (2) — the same tag `3 + 4`, `2**40` and `int("99")` wear, since
  1-vs-2 is an integer WIDTH distinction and says nothing about callability.
  Refusing tag 2 would have broken every ordinary call through a def value (106
  of them across the .npy corpus, measured), so `(3 + 4)(x)` jumped to address 7
  and dumped core and NO test on the tag could have stopped it.

  A callable now carries VT_CALLABLE (12) — stamped in the backends'
  variant-boxing tag selection off the SOURCE IR node (IRSrcIsCallable: a code
  address, or the pyboundfn_*/pyclosure_* chain a lambda in an argument position
  lowers to), see defs.inc — so the tags finally partition and the guard can
  state what IS callable:

    8  VT_BOUNDMETHOD  {code, recv} pair (pybound_new)
    9  VT_PYCLOSURE    pyeval source closure
    10 VT_BOUNDFN      lifted bound-fn
    11 VT_CLASSREF     a class used as a value — constructs
    12 VT_CALLABLE     a plain compiled code address
    7  VT_OBJECT       ONLY when its class defines __call__

  Everything else is refused, which is strictly more than the old list caught:
  VT_INT64, VT_EMPTY-with-a-payload, and any tag added later that forgets to say
  whether it is code. 8 and 11 are unreachable in practice (pycallback_is /
  pyclassref_is short-circuit ahead of every caller) and are listed anyway — an
  allow-list fails CLOSED, so naming one tag too many costs nothing and omitting
  one costs a TypeError on working code. }
var t, sk: Int64;
begin
  { TypeError, not a bare Exception: `except TypeError:` must see it. This was
    the one raise site of the family left in pyeval when the pylib ones were
    converted (bug-nilpy-pytypeerror-halts-instead-of-raising), so `n()` on a
    None binding was catchable only as `except Exception:` while every other
    NilPy TypeError matched by name. The class name is printed by the unhandled
    handler, so the text stays identical without the literal prefix. }
  if PPyRec(@cb)^.Payload = 0 then
    raise TypeError.Create('''' + pytype_name_v(cb) + ''' object is not callable');

  t := PPyRec(@cb)^.VType;
  if (t = VT_NC_BOUNDMETHOD) or (t = VT_PYCLOSURE) or (t = VT_BOUNDFN) or
     (t = VT_CLASSREF) or (t = VT_CALLABLE) or (t = VT_BTYPE) then Exit;

  { A class INSTANCE (tag 7) — a list, dict, tuple or a user object. Callable
    only if its class defines `__call__`; otherwise the payload is an instance
    pointer and jumping to it faults. An instance that DOES define `__call__`
    falls through to the existing path rather than being refused here — wiring
    that dispatch up is its own ticket
    (bug-nilpy-a-call-dunder-on-an-instance-is-not-dispatched); refusing it
    would be a regression, so this arm stays narrow. }
  if t = VT_NC_OBJECT then
  begin
    { a builtin's method held as a value -- see TPyBuiltinMethod }
    if TObject(Pointer(NativeInt(PPyRec(@cb)^.Payload))) is TPyBuiltinMethod then Exit;
    if PyFindMethCI(GetInstanceRTTI(Pointer(NativeInt(PPyRec(@cb)^.Payload))),
                    '__call__') = nil then
      if PyClsAttrSlotOf(Pointer(GetInstanceRTTI(Pointer(NativeInt(PPyRec(@cb)^.Payload)))), '__call__', sk) = nil then
      raise TypeError.Create('''' + pytype_name_v(cb) + ''' object is not callable');
    Exit;
  end;

  { the allow-list's closing arm: an int, a float, a string, a promo, a tag
    nobody has classified — none of them is code. }
  raise TypeError.Create('''' + pytype_name_v(cb) + ''' object is not callable');
end;

{ Call a builtin's method held as a value (TPyBuiltinMethod) on an argument
  list: an object receiver (list, dict, ...) through the compiled by-name
  dispatcher, a scalar one (str, int, float) through the evaluator's, which is
  the only by-name table for those. Shared by PyCallDunder (`f()` on a
  variant) and PyCallKey1 (map/filter/sorted handed `s.upper`). }
{ the optional start and stop of index(x, start, stop) }
procedure PyIndexBounds(args: TPyList; var start, stop: Int64);
begin
  start := 0;
  stop := 9223372036854775807;
  if args.count > 1 then start := pyvar_to_int(args.at(1));
  if args.count > 2 then stop := pyvar_to_int(args.at(2));
end;

function PyIntBytesL(const recv: Variant; const name: AnsiString;
                     args, kwNames, kwVals: TPyList): Variant;
{ int.to_bytes(length=1, byteorder='big', *, signed=False) and
  int.from_bytes(bytes, byteorder='big', *, signed=False), held as a value }
var v: array[0..2] of Variant; has: array[0..2] of Boolean; i, k: Integer; nm: AnsiString; sg: Boolean;
begin
  for i := 0 to 2 do begin has[i] := False; v[i] := pynone; end;
  if args.count > 2 then
    raise TypeError.Create(name + '() takes at most 2 positional arguments (' + pystr_of(Int64(args.count)) + ' given)');
  for i := 0 to args.count - 1 do begin v[i] := args.at(i); has[i] := True; end;
  if kwNames <> nil then
    for i := 0 to kwNames.count - 1 do
    begin
      nm := pystr_of(kwNames.at(i));
      k := -1;
      if (nm = 'length') and (name = 'to_bytes') or (nm = 'bytes') and (name = 'from_bytes') then k := 0
      else if nm = 'byteorder' then k := 1
      else if nm = 'signed' then k := 2;
      if k < 0 then raise TypeError.Create(name + '() got an unexpected keyword argument ''' + nm + '''');
      if has[k] then
        raise TypeError.Create('argument for ' + name + '() given by name (''' + nm + ''') and position (' + pystr_of(Int64(k + 1)) + ')');
      v[k] := kwVals.at(i);
      has[k] := True;
    end;
  if not has[1] then v[1] := 'big';
  sg := has[2] and pyvar_to_bool(v[2]);
  if name = 'to_bytes' then
  begin
    if not has[0] then v[0] := 1;
    Result := PyBoxObjNew(Pointer(pybytes_in_order(pyint_to_bytes_v(recv, pyvar_to_int(v[0]), sg), v[1])));
  end
  else
  begin
    if not has[0] then raise TypeError.Create('from_bytes() missing required argument ''bytes'' (pos 1)');
    if (pyvartag(v[0]) <> 7) or not (TObject(pyvarobj(v[0])) is TPyBytes) then
      raise TypeError.Create('cannot convert ''' + pytype_name_v(v[0]) + ''' object to bytes');
    Result := pyint_from_bytes_v(pybytes_in_order(TPyBytes(pyvarobj(v[0])), v[1]), sg);
  end;
end;

procedure PyBuiltinMethodKw(m: TPyBuiltinMethod; args, kwNames, kwVals: TPyList;
                            var res: Variant); forward;
procedure PyBuiltinMethodCallL(inst: Pointer; args: TPyList; var res: Variant); forward;

procedure PyTypeMethodL(m: TPyBuiltinMethod; args, kwNames, kwVals: TPyList; var res: Variant);
{ `getattr(str, "upper")(s)`: a class method, or the method of the first argument }
var t, an, nm: AnsiString; b: TPyBuiltinMethod; l: TPyList; i: Integer; r, me: Variant; by: TPyBytes; take: Boolean;
begin
  r := m.FRecv;
  t := pybtype_name(PPyRec(@r)^.Payload);
  nm := m.FName;
  if t = 'object' then
  begin
    if not PyObjectDunder(r, nm, args, res) then raise TypeError.Create('Nil Python: object.' + nm + ' is not supported here');
    Exit;
  end;
  if nm = 'from_bytes' then begin res := PyIntBytesL(m.FRecv, nm, args, kwNames, kwVals); Exit; end;
  if (nm = 'fromhex') and (args.count = 1) then
  begin
    if t = 'float' then res := pyfloat_fromhex(pystr_of(args.at(0)))
    else if t = 'bytes' then res := PyBoxObjNew(Pointer(pybytes_fromhex(pystr_of(args.at(0)))))
    else 
    begin
      by := pybytes_fromhex(pystr_of(args.at(0)));
      by.FIsByteArray := True;
      res := PyBoxObjNew(Pointer(by));
    end;
    Exit;
  end;
  if (nm = 'fromkeys') and (args.count in [1, 2]) then
  begin
    if args.count = 1 then res := PyBoxObjNew(Pointer(pydict_fromkeys(args.at(0))))
    else res := PyBoxObjNew(Pointer(pydict_fromkeys(args.at(0), args.at(1))));
    Exit;
  end;
  if (nm = 'maketrans') and (args.count = 2) and pyvar_is_strtag(args.at(0)) and pyvar_is_strtag(args.at(1)) then
  begin
    res := PyBoxObjNew(Pointer(pystr_maketrans(pystr_of(args.at(0)), pystr_of(args.at(1)))));
    Exit;
  end;
  if args.count = 0 then
    raise TypeError.Create('unbound method ' + t + '.' + nm + '() needs an argument');
  an := pytype_name_v(args.at(0));
  if (an <> t) and not ((t = 'int') and (an = 'bool')) and
     not ((pyvartag(args.at(0)) = 7) and PyIsSubObj(TObject(pyvarobj(args.at(0))))) then
    raise TypeError.Create('descriptor ''' + nm + ''' for ''' + t + ''' objects doesn''t apply to a ''' + an + ''' object');
  { an instance of a class that has an nm of its own: the builtin's all the same }
  me := args.at(0);
  take := False;
  if pyvartag(me) = 7 then
    if PyIsSubObj(TObject(pyvarobj(me))) then
      if PyClsBtHas(GetInstanceRTTI(pyvarobj(me)), nm) < 0 then
      begin
        if (t = 'str') or (t = 'int') or (t = 'float') then me := pyvar_plain(me) else me := pysuper_view(me);
        take := Pos(' ' + nm + ' ', ' append clear extend insert pop remove reverse sort update setdefault popitem add discard ' +
                    'difference_update intersection_update symmetric_difference_update __setitem__ __delitem__ __iadd__ ' +
                    '__imul__ __ior__ __iand__ __isub__ __ixor__ appendleft extendleft popleft rotate ') > 0;
      end;
  r := pydynattr_get_v(me, nm);
  l := TPyList.Create;
  for i := 1 to args.count - 1 do l.append(args.at(i));
  try
    if (pyvartag(r) = 7) and (TObject(pyvarobj(r)) is TPyBuiltinMethod) then
    begin
      b := TPyBuiltinMethod(pyvarobj(r));
      if (kwNames <> nil) and (kwNames.count > 0) then PyBuiltinMethodKw(b, l, kwNames, kwVals, res)
      else PyBuiltinMethodCallL(Pointer(b), l, res);
    end
    else res := pyvar_callv_kw_star(r, l, kwNames, kwVals);
    if take then
    begin
      if (pyvartag(res) = 7) and (pyvarobj(res) = pyvarobj(me)) then res := args.at(0);
      r := pysuper_take(args.at(0), me);
    end;
  finally
    l.Free;
  end;
end;

{ object's own methods by name on an object of the program's classes, or asked of
  a class: `getattr(o, "__eq__")(p)`, `getattr(C, "__repr__")(o)`. }
function PyObjectDunder(const recv: Variant; const nm: AnsiString; args: TPyList; var res: Variant): Boolean;
var me, b: Variant; n, i: Integer; c: Pointer; exc: Boolean; l: TPyList;

  function Own(const m: AnsiString): Boolean;
  begin
    Own := PyFindMethCI(PClassRTTI(c), m) <> nil;
  end;

begin
  Result := False;
  me := recv;
  n := 0;
  if (pyvartag(me) = 11) or (pyvartag(me) = 13) then
  begin
    if args.count = 0 then raise TypeError.Create('unbound method object.' + nm + '() needs an argument');
    me := args.at(0);
    n := 1;
    if (nm = '__new__') and (pyvartag(me) = 11) then begin res := pynew_raw(me); Result := True; Exit; end;
  end;
  if (pyvartag(me) <> 7) or (pyvarobj(me) = nil) then
  begin
    if n = 0 then Exit;
    l := TPyList.Create;
    for i := 1 to args.count - 1 do l.append(args.at(i));
    try
      Result := PyDunderByName(me, nm, l, res);
    finally
      l.Free;
    end;
    Exit;
  end;
  c := GetInstanceRTTI(pyvarobj(me));
  exc := TObject(pyvarobj(me)) is BaseException;
  Result := True;
  if args.count > n then b := args.at(n) else b := pynone;
  if args.count = n then
  begin
    if nm = '__repr__' then
    begin
      if exc then res := MakeStr(pyrepr_of(me)) else res := MakeStr(pyobj_plain_repr(me));
    end
    else if nm = '__str__' then
    begin
      if exc then res := MakeStr(pystr_of(me)) else res := MakeStr(pyrepr_of(me));
    end
    else if nm = '__hash__' then
    begin
      if Own('__hash__') then res := Int64(NativeUInt(pyvarobj(me)) shr 4) else res := pyvar_of_int(pyhash_v(me));
    end
    else if nm = '__sizeof__' then res := Int64(48)
    else if nm = '__dir__' then res := PyBoxObjNew(Pointer(pyobject_dir(me)))
    else if nm = '__init__' then res := pynone
    else Result := False;
    Exit;
  end;
  if args.count = n + 2 then
  begin
    Result := nm = '__setattr__';
    if not Result then Exit;
    pydynattr_set_v(me, pystr_of(b), args.at(n + 1));
    res := pynone;
    Exit;
  end;
  if (nm = '__eq__') or (nm = '__ne__') then
  begin
    if (nm = '__ne__') and Own('__eq__') then
    begin
      res := pydynattr_get_v(me, '__eq__');
      res := pyvar_callv1(res, b);
      if not pyvar_notimpl(res) then res := pyvar_of_bool(not pyvar_to_bool(res));
    end
    else if (pyvartag(b) = 7) and (pyvarobj(b) = pyvarobj(me)) then res := pyvar_of_bool(nm = '__eq__')
    else res := pynotimplemented;
  end
  else if (nm = '__lt__') or (nm = '__le__') or (nm = '__gt__') or (nm = '__ge__') then res := pynotimplemented
  else if nm = '__format__' then
  begin
    if pystr_of(b) <> '' then
      raise TypeError.Create('unsupported format string passed to ' + pytype_name_v(me) + '.__format__');
    res := MakeStr(pystr_of(me));
  end
  else if nm = '__getattribute__' then res := pyobj_getattribute(me, pystr_of(b))
  else if nm = '__delattr__' then begin pydynattr_del_v(me, pystr_of(b)); res := pynone; end
  else Result := False;
end;

procedure PyBuiltinMethodCallL(inst: Pointer; args: TPyList; var res: Variant);
var kw: TPyList; brecv: Variant; nm: AnsiString; done: Boolean; dct: TPyDict; rng: TPyRange;
    i1, i2: Int64;
begin
    if pyvartag(TPyBuiltinMethod(inst).FFunc) <> 0 then
    begin
      PyBuiltinMethodKw(TPyBuiltinMethod(inst), args, nil, nil, res);
      Exit;
    end;
    if TPyBuiltinMethod(inst).FMeth <> nil then
    begin
      kw := TPyList.Create;
      try
        brecv := pyunbound_bind(inst, args, kw);
        res := pyvar_callv_kw_star(brecv, kw, TPyList(nil), TPyList(nil));
      finally
        kw.Free;
      end;
      Exit;
    end;
    kw := TPyList.Create;
    try
      { an object receiver (list, dict, ...) has the compiled by-name dispatcher;
        a scalar one (str, int) the evaluator's, which is the only by-name table
        for those }
      brecv := TPyBuiltinMethod(inst).FRecv;
      nm := TPyBuiltinMethod(inst).FName;
      if pyvartag(brecv) = 13 then
      begin
        PyTypeMethodL(TPyBuiltinMethod(inst), args, nil, nil, res);
        Exit;
      end;
      if (Copy(nm, 1, 2) = '__') and PyDunderByName(brecv, nm, args, res) then Exit;
      if (Copy(nm, 1, 2) = '__') and ((pyvartag(brecv) = 11) or (pyvartag(brecv) = 7)) then
        if PyObjectDunder(brecv, nm, args, res) then Exit;
      if (nm = 'format') and (pyvartag(brecv) in [5, 6]) then
      begin
        PyBuiltinMethodKw(TPyBuiltinMethod(inst), args, nil, nil, res);
        Exit;
      end;
      if nm = 'to_bytes' then
      begin
        res := PyIntBytesL(brecv, nm, args, nil, nil);
        Exit;
      end;
      done := False;
      { The RTTI lookup pydyn_methl does finds a method by NAME, so it cannot
        see dict's views (keylist/vallist/itemlist on the class) and takes the
        FIRST of an overload pair: `d.get` held as a value answered None for
        `g("z", 9)`. The arity-split ones are picked here. }
      if (PPyRec(@brecv)^.VType = 7) and (TObject(pyvarobj(brecv)) is TPyDict) then
      begin
        dct := TPyDict(pyvarobj(brecv));
        done := True;
        if (nm = 'keys') and (args.count = 0) then res := PyBoxObjNew(Pointer(dct.keyview))
        else if (nm = 'values') and (args.count = 0) then res := PyBoxObjNew(Pointer(dct.valview))
        else if (nm = 'items') and (args.count = 0) then res := PyBoxObjNew(Pointer(dct.itemview))
        else if (nm = 'get') and (args.count = 1) then res := dct.get(args.at(0))
        else if (nm = 'get') and (args.count = 2) then res := dct.get(args.at(0), args.at(1))
        else if (nm = 'pop') and (args.count = 1) then res := dct.pop(args.at(0))
        else if (nm = 'pop') and (args.count = 2) then res := dct.pop(args.at(0), args.at(1))
        else if (nm = 'setdefault') and (args.count = 1) then res := dct.setdefault(args.at(0), pynone)
        else if (nm = 'setdefault') and (args.count = 2) then res := dct.setdefault(args.at(0), args.at(1))
        else done := False;
      end
      else if (PPyRec(@brecv)^.VType = 7) and (TObject(pyvarobj(brecv)) is TPyList) then
      begin
        done := True;
        if (nm = 'pop') and (args.count = 0) then res := TPyList(pyvarobj(brecv)).pop
        else if (nm = 'pop') and (args.count = 1) then
          res := TPyList(pyvarobj(brecv)).pop(pyidx_of(pyvar_as_int(args.at(0))))
        else if (nm = 'count') and (args.count = 1) then      { the first of its pair is the length }
          res := Int64(TPyList(pyvarobj(brecv)).count(args.at(0)))
        else if (nm = 'index') and (args.count in [1..3]) then
        begin
          PyIndexBounds(args, i1, i2);
          res := Int64(TPyList(pyvarobj(brecv)).index(args.at(0), i1, i2));
        end
        else done := False;
      end
      else if (nm = 'index') and (args.count in [2, 3]) and (PPyRec(@brecv)^.VType = 7) and
              (TObject(pyvarobj(brecv)) is TPyDeque) then
      begin
        done := True;
        PyIndexBounds(args, i1, i2);
        res := Int64(TPyDeque(pyvarobj(brecv)).index(args.at(0), i1, i2));
      end
      { these answer a machine integer, or are no method of the class at all }
      else if (PPyRec(@brecv)^.VType = 7) and (args.count = 1) and ((nm = 'count') or (nm = 'index')) then
      begin
        if (nm = 'count') and (TObject(pyvarobj(brecv)) is TPyBytes) then
        begin
          done := True;
          res := Int64(TPyBytes(pyvarobj(brecv)).count(args.at(0)));
        end
        else if TObject(pyvarobj(brecv)) is TPyDeque then
        begin
          done := True;
          if nm = 'count' then res := Int64(TPyDeque(pyvarobj(brecv)).count(args.at(0)))
          else res := Int64(TPyDeque(pyvarobj(brecv)).index(args.at(0)));
        end
        else if TObject(pyvarobj(brecv)) is TPyRange then
        begin
          done := True;
          rng := TPyRange(pyvarobj(brecv));
          if pyvar_contains(brecv, args.at(0)) then
          begin
            if nm = 'count' then res := Int64(1)
            else res := (pyvar_to_int(args.at(0)) - rng.FStart) div rng.FStep;
          end
          else if nm = 'count' then res := Int64(0)
          else raise ValueError.Create(pyrepr_of(args.at(0)) + ' is not in range');
        end;
      end;
      if done then
      else if (PPyRec(@brecv)^.VType = 7) and (Copy(nm, 1, 2) = '__') and (pyvarobj(brecv) <> nil) and
              (PyFindMethCI(GetInstanceRTTI(pyvarobj(brecv)), nm) = nil) then
        { the dispatcher would come back here }
        raise TypeError.Create('Nil Python: ' + nm + ' of a ' + pytype_name_v(brecv) + ' object is not supported')
      else if PPyRec(@brecv)^.VType = 7 then
        res := pydyn_methl(TPyBuiltinMethod(inst).FRecv, TPyBuiltinMethod(inst).FName,
                           '', args)
      else
        PyEvalMethodOn(TPyBuiltinMethod(inst).FRecv, TPyBuiltinMethod(inst).FName,
                       args, kw, False, res);
    finally
      kw.Free;
    end;
end;

function PyCallDunder(const cb: Variant; n: Integer;
                      const a0, a1, a2: Variant; var res: Variant): Boolean;
{ `obj(...)` where obj is a class INSTANCE whose class defines `__call__` —
  Python's callable-object protocol. Answers False for anything else, so each
  pyvar_callv<n> can offer the value here and fall through unchanged.

  PyNotCallable has always let this shape past (it refuses a tag-7 instance only
  when the class has NO `__call__`), and past it the payload — an INSTANCE
  POINTER — was called as a code address, which dumps core.

  Only the DYNAMIC receiver ever got here, and that is why the bug outlived so
  much: `c(5)` on a named local works and always has, because the frontend knows
  c's class and lowers a direct method call. Reach the same instance through a
  dict, a list, a call result or an unannotated parameter and the receiver is a
  variant, this dispatcher runs, and it faulted. Measured on `pinned`: `c(5)`
  printed 10, `{"c": c}["c"](5)` segfaulted
  (bug-nilpy-a-call-dunder-on-an-instance-is-not-dispatched, whose own repro is
  the passing static form).

  PyHostCall is the existing by-name trampoline and handles the ABI shapes, so
  this is a receiver + an argument list and nothing else. It is reached only
  after PyFindMethCI has confirmed the method, which is what makes PyHostCall's
  missing-method Halt unreachable from here. }
var inst: Pointer; args: TPyList; mi: PMethInfo; pair: Variant; sk: Int64;
    sig: Pointer;
begin
  PyCallDunder := False;
  if PPyRec(@cb)^.VType <> VT_NC_OBJECT then Exit;
  inst := Pointer(NativeInt(PPyRec(@cb)^.Payload));
  if inst = nil then Exit;
  { `f = s.upper; f()` -- a builtin's method held as a value calls through the
    by-name dispatcher a dynamic `recv.name(...)` uses.
    bug-n-getattr-with-a-literal-method-name-on-a-builtin-container-or-str-is-refused }
  if TObject(inst) is TPyBuiltinMethod then
  begin
    args := TPyList.Create;
    if n >= 1 then args.append(a0);
    if n >= 2 then args.append(a1);
    if n >= 3 then args.append(a2);
    try
      PyBuiltinMethodCallL(inst, args, res);
    finally
      args.Free;
    end;
    PyCallDunder := True;
    Exit;
  end;
  mi := PyFindMethCI(GetInstanceRTTI(inst), '__call__');
  if mi = nil then
  begin
    { stored on the class }
    if PyClsAttrSlotOf(Pointer(GetInstanceRTTI(inst)), '__call__', sk) = nil then Exit;
    args := TPyList.Create;
    if n >= 1 then args.append(a0);
    if n >= 2 then args.append(a1);
    if n >= 3 then args.append(a2);
    try
      pair := pydynattr_get_v(cb, '__call__');
      res := pyvar_callv_kw_star(pair, args, TPyList(nil), TPyList(nil));
    finally
      args.Free;
    end;
    PyCallDunder := True;
    Exit;
  end;
  { A `__call__(self, *args)` COLLECTS: PyHostCall passes arguments one slot
    each, so the collector read a loose argument as its packed tuple and the
    program segfaulted -- `functools.lru_cache`'s wrapper reached through a
    decorator factory's result is exactly this. The bound pair packs (the same
    pybound_new_star the getattr bridge builds from these two words, and safe
    for the same reason: `__call__` is always normalised to the all-variant
    ABI, PyMethodUsedAsValue). The star index is in SIGNATURE space in the
    Flags word, +1 so that 0 means none; the pair wants the callee's own. }
  sig := PyMethSig(mi, Integer(mi^.Arity) - 1);
  if (sig <> nil) and not PyMethIsHost(mi) then
  begin
    PXXObjRetain(inst);
    try
      Result := pybound_direct(mi^.Code, inst, mi^.RetKind <> 0,
                               Integer((mi^.Flags shr 8) and 255) - 2, sig, n, a0, a1, a2, res);
    finally
      PXXObjRelease(inst);
    end;
    if Result then Exit;
  end;
  if (((mi^.Flags shr 8) and 255) > 0) or (PySigKwSlot(sig) >= 0) or (PySigKwOnlyAt(sig) >= 0) then
  begin
    { the signature goes along: without it a `**kwargs` beside the star was not
      filled and the body read whatever the slot held }
    pair := pybound_new_sig(mi^.Code, inst, mi^.RetKind <> 0,
                            Integer((mi^.Flags shr 8) and 255) - 2, sig);
    case n of
      0: res := pybound_callv0(pair);
      1: res := pybound_callv1(pair, a0);
      2: res := pybound_callv2(pair, a0, a1);
    else
      res := pybound_callv3(pair, a0, a1, a2);
    end;
    PyCallDunder := True;
    Exit;
  end;
  args := TPyList.Create;
  if n >= 1 then args.append(a0);
  if n >= 2 then args.append(a1);
  if n >= 3 then args.append(a2);
  PyHostCall(inst, '__call__', args, TPyList(nil), res);
  args.Free;
  PyCallDunder := True;
end;

procedure PySortByKey(l: TPyList; const key: Variant; rev: Boolean);
{ list.sort with the key a value: sorts (key, place, item), the place counting
  down for reverse so that equal keys keep their order }
var w, t: TPyList; i, n: Integer; d: Variant;
begin
  if pyvartag(key) = 0 then begin d := l.sort(nil, rev); Exit; end;
  n := l.count;
  w := TPyList.Create;
  for i := 0 to n - 1 do
  begin
    t := TPyList.Create;
    t.append(pyvar_callv1(key, l.at(i)));
    if rev then t.append(Int64(n - i)) else t.append(Int64(i));
    t.append(l.at(i));
    w.append(PyBoxObjNew(Pointer(t)));
  end;
  if l.count <> n then raise ValueError.Create('list modified during sort');
  d := w.sort(nil, rev);
  for i := 0 to n - 1 do
    l.put(i, TPyList(pyvarobj(w.at(i))).at(2));
  PXXObjRelease(Pointer(w));
end;

procedure PyBuiltinMethodKw(m: TPyBuiltinMethod; args, kwNames, kwVals: TPyList;
                            var res: Variant);
{ `f = s.split; f(",", maxsplit=1)`: the call by name, which knows the keywords
  of the runtime's own methods. }
var l, none: TPyList; spec: AnsiString; i: Integer; c: Variant; rev: Boolean;
begin
  if pyvartag(m.FFunc) <> 0 then
  begin
    l := TPyList.Create;
    l.append(m.FRecv);
    if args <> nil then
      for i := 0 to args.count - 1 do l.append(args.at(i));
    if kwNames <> nil then c := pyvar_callv_kw_star(m.FFunc, l, kwNames, kwVals)
    else
    begin
      none := TPyList.Create;
      c := pyvar_callv_kw_star(m.FFunc, l, none, none);
      PXXObjRelease(Pointer(none));
    end;
    PXXObjRelease(Pointer(l));
    res := c;
    Exit;
  end;
  if pyvartag(m.FRecv) = 13 then
  begin
    PyTypeMethodL(m, args, kwNames, kwVals, res);
    Exit;
  end;
  if (m.FName = 'format') and (pyvartag(m.FRecv) in [5, 6]) then
  begin
    c := pyfmt_beginv(m.FRecv);
    for i := 0 to args.count - 1 do c := pyfmt_pos(c, args.at(i));
    if kwNames <> nil then
    for i := 0 to kwNames.count - 1 do
      c := pyfmt_name(c, pystr_of(kwNames.at(i)), kwVals.at(i));
    res := pyfmt_end(c);
    Exit;
  end;
  if m.FName = 'to_bytes' then
  begin
    res := PyIntBytesL(m.FRecv, m.FName, args, kwNames, kwVals);
    Exit;
  end;
  if (m.FName = 'sort') and (pyvartag(m.FRecv) = 7) and (TObject(pyvarobj(m.FRecv)) is TPyList) then
  begin
    c := pynone;
    rev := False;
    if args.count > 0 then raise TypeError.Create('sort() takes no positional arguments');
    for i := 0 to kwNames.count - 1 do
      if pystr_of(kwNames.at(i)) = 'key' then c := kwVals.at(i)
      else if pystr_of(kwNames.at(i)) = 'reverse' then rev := pyvar_to_bool(kwVals.at(i))
      else raise TypeError.Create('sort() got an unexpected keyword argument ''' + pystr_of(kwNames.at(i)) + '''');
    PySortByKey(TPyList(pyvarobj(m.FRecv)), c, rev);
    res := pynone;
    Exit;
  end;
  l := TPyList.Create;
  spec := '>';
  for i := 0 to args.count - 1 do l.append(args.at(i));
  for i := 0 to kwNames.count - 1 do
  begin
    if i > 0 then spec := spec + '|';
    spec := spec + pystr_of(kwNames.at(i));
    l.append(kwVals.at(i));
  end;
  res := pydyn_methl(m.FRecv, m.FName, spec, l);
  l.Free;
end;

function PyCallDunderL(const cb: Variant; args, kwNames, kwVals: TPyList;
                       var res: Variant): Boolean;
{ PyCallDunder for any number of arguments, and keywords: the instance's own
  `__call__` as a bound value. }
var inst: Pointer; m: Variant; rest: TPyList; sk: Int64;
begin
  Result := False;
  if PPyRec(@cb)^.VType <> VT_NC_OBJECT then Exit;
  inst := Pointer(NativeInt(PPyRec(@cb)^.Payload));
  if (inst = nil) or pyclosure_is(inst) or pyboundfn_is(inst) then Exit;
  if TObject(inst) is TPyBuiltinMethod then
  begin
    if (kwNames <> nil) and (kwNames.count > 0) then
    begin
      if TPyBuiltinMethod(inst).FMeth = nil then
        PyBuiltinMethodKw(TPyBuiltinMethod(inst), args, kwNames, kwVals, res)
      else
      begin
        rest := TPyList.Create;
        try
          m := pyunbound_bind(inst, args, rest);
          res := pyvar_callv_kw_star(m, rest, kwNames, kwVals);
        finally
          rest.Free;
        end;
      end;
    end
    else
      PyBuiltinMethodCallL(inst, args, res);
    Result := True;
    Exit;
  end;
  if PyFindMethCI(GetInstanceRTTI(inst), '__call__') = nil then
    if PyClsAttrSlotOf(Pointer(GetInstanceRTTI(inst)), '__call__', sk) = nil then Exit;
  m := pydynattr_get_v(cb, '__call__');
  res := pyvar_callv_kw_star(m, args, kwNames, kwVals);
  Result := True;
end;

{ what `raise v` raises: an instance of v where that is a class }
function pyraise_class(const v: Variant): Variant;
begin
  if pyclassref_is(v) or pybtype_is(v) then Result := pyvar_callv0(v) else Result := v;
end;

function pyvar_callv0(const cb: Variant): Variant;
var o: Pointer; aLo, aHi: Int64; f0: TPyCallFn0; args: TPyList;
begin
  Result := pynone;
  if pycallback_is(cb) then begin Result := pybound_callv0(cb); Exit; end;
  { a CLASS reached as a VALUE constructs — told apart by its own tag, which
    is the whole reason VT_CLASSREF exists (an untagged blob address is
    indistinguishable from the code address a plain def rides as, and this
    site would have jumped into the RTTI blob). }
  if pyclassref_is(cb) then begin PyClassRefNew(cb, 0, pynone, pynone, pynone, pynone, Result); Exit; end;
  { the zero-argument form of the same thing — `list()` through a binding }
  if pybtype_is(cb) then begin pybtype_call0(cb, Result); Exit; end;
  if (PPyRec(@cb)^.VType = VT_NC_OBJECT) and PyCallDunder(cb, 0, pynone, pynone, pynone, Result) then Exit;
  PyNotCallable(cb);
  o := PyCallableObj(cb);
  if PyClosureArityBad(o, 0, aLo, aHi) then PyRaiseArity(0, aLo, aHi);
  if PyBoundFnArityBad(o, 0, aLo, aHi) then PyBoundFnRaise(o, 0, aLo, aHi);
  if o <> nil then
  begin
    if pyclosure_is(o) then
    begin
      args := TPyList.Create;
      PyCallClosureBody(PClosureObj(o)^.Cidx, args, Result);
      args.Free;
    end
    else pyboundfn_callvn(o, pynone, pynone, pynone, 0, Result);
    Exit;
  end;
  f0 := TPyCallFn0(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f0();
end;

function PyBoundFnCallKwV(o: PBoundFnObj; nPos: Integer; var pos: TPyBfnArgv;
                          kwNames, kwVals: TPyList): Variant;
{ A keyword argument through a LIFTED bound-fn -- a lambda or a nested def taken
  as a value (tag 10). The names come from the same signature record the tag-8
  pair reads, through the same lookup (PySigFindParam), which is the whole point
  of putting Sig on this carrier: one record answers the question for both.

  The default VALUES still come from the bound slots, not from the record. A
  lambda's default is captured per INSTANCE (`mk(1)` and `mk(2)` each build a
  lambda whose `y=k` differs) while the record holds ONE static array per proc,
  so the record cannot express them and pyboundfn_setdefaults stays. Names are
  static per proc and these defaults are not: that is the line between the two
  mechanisms, and it is a property of the language, not of this code.

  Caller-visible positions are NDefBase + NDef -- NOT the record's TotN, which
  counts the LIFTED signature including the capture parameters the frontend
  appended. A keyword naming a capture is therefore an unexpected keyword, which
  is what CPython answers for a name that is not a parameter. }
var av: TPyBfnArgv;
    supplied: Int64;
    i, hit, nkw, visible, req, nargs, si, ks: Integer;
    lack: Int64;
    kn: AnsiString;
    kwd: TPyDict;
begin
  Result := pynone;
  nkw := 0;
  if kwNames <> nil then nkw := kwNames.count;
  { A `*args` callee takes keywords too, as long as each one either names a
    parameter BEFORE the star (bound in its slot, which stays below the star so
    the packing is unchanged) or lands in a `**kwargs` collector. That is the
    decorator idiom, `def wrapper(*args, **kwargs)`, which used to refuse
    every keyword call by name. A callee that collects *args and has no
    `**kwargs` still refuses a keyword past the star, as CPython does.
    feature-n-a-kwargs-collecting-callee-through-a-callable-value }
  si := Integer(o^.StarIdx);
  ks := PySigKwSlot(o^.Sig);
  kwd := nil;
  if o^.Sig = nil then
    raise TypeError.Create('this callable value carries no parameter names, '
            + 'so a keyword argument cannot be matched to a parameter');
  if o^.Layout <> 0 then
  begin
    PXXObjRetain(Pointer(o));
    try
      PyBoundFnCallLayout(o, pos, nPos, nil, kwNames, kwVals, Result);
    finally
      PXXObjRelease(Pointer(o));
    end;
    Exit;
  end;
  if nPos > 8 then
    raise TypeError.Create('a keyword argument through a callable value is '
            + 'not supported yet past eight positional arguments');
  { NDefBase < 0 is pyboundfn_new's "arity unchecked" -- the lenient callback
    bridges. Nothing there can tell a parameter from a capture, so the visible
    window is the own-parameter count and nothing counts as required. }
  if o^.NDefBase >= 0 then
  begin
    visible := o^.NDefBase + o^.NDef;
    req := o^.NDefBase;
  end
  else
  begin
    visible := o^.NOwn;
    req := 0;
  end;
  for i := 0 to 7 do
    if i < nPos then av[i] := pos[i] else av[i] := pynone;
  if (nPos > visible) and (si < 0) and (o^.NDefBase >= 0) then
  begin
    PySigKwCheck(o^.Sig, nPos, visible, kwNames);
    PySigSurplusOf(o^.Sig, req, visible, nPos);
  end;
  supplied := 0;
  for i := 0 to nPos - 1 do supplied := supplied or (Int64(1) shl i);
  nargs := nPos;
  for i := 0 to nkw - 1 do
  begin
    kn := pystr_of(kwNames.at(i));
    hit := PySigFindParam(o^.Sig, kn);
    { a lambda without a required parameter is lifted with a dummy first one }
    if (o^.NDefBase = 0) and (o^.NOwn = 1) and (si < 0) then hit := hit - 1;
    if (hit < 0) or (hit >= visible) or (hit = ks) or
       ((si >= 0) and (hit >= si)) then
    begin
      { no parameter claims it: the collector's, when there is one }
      if ks < 0 then
        PySigNoKw(o^.Sig, kn);
      if kwd = nil then kwd := TPyDict.Create;
      kwd.store(kwNames.at(i), kwVals.at(i));
      Continue;
    end;
    if hit > 7 then
      raise TypeError.Create('a keyword argument through a callable value is '
              + 'not supported yet past eight parameters');
    if (supplied shr hit) and 1 = 1 then
      raise TypeError.Create(PySigWho(o^.Sig) + 'got multiple values for argument ''' + kn + '''');
    av[hit] := kwVals.at(i);
    supplied := supplied or (Int64(1) shl hit);
    if hit + 1 > nargs then nargs := hit + 1;
  end;
  { counted AFTER the keywords are bound, because a keyword can supply a
    REQUIRED parameter -- `r(a=1, b=2)` supplies both and passes none
    positionally. The same rule the tag-8 path states. }
  lack := 0;
  for i := 0 to req - 1 do
    if ((supplied shr i) and 1 = 0) and (i <> si) and (i <> ks) then lack := lack or (Int64(1) shl i);
  if lack <> 0 then
  begin
    if kwd <> nil then PXXObjRelease(Pointer(kwd));
    PySigMissing(o^.Sig, lack);
  end;
  { A HOLE below nargs -- `f(0, c=9)` leaving b unsupplied -- must keep b's
    default, so the supplied mask travels with the call instead of the callee
    reading the pynone sitting in the slot. }
  try
    pyboundfn_call_argv(Pointer(o), av, nargs, supplied, Result, kwd);
  finally
    if kwd <> nil then PXXObjRelease(Pointer(kwd));
  end;
end;

function PyBoundFnCallKw(o: PBoundFnObj; nPos: Integer;
                         const a0, a1, a2, a3: Variant;
                         kwNames, kwVals: TPyList): Variant;
var pos: TPyBfnArgv; i: Integer;
begin
  pos[0] := a0; pos[1] := a1; pos[2] := a2; pos[3] := a3;
  for i := 4 to 7 do pos[i] := pynone;
  Result := PyBoundFnCallKwV(o, nPos, pos, kwNames, kwVals);
end;

{ A builtin type held as a value, called with two arguments or with keywords:
  `int(s, 2)`, `int(s, base=2)`, `dict(a=1)`, `dict(d, a=1)`. }
procedure PyBTypeCallArgs(const cb: Variant; n: Integer; const a0, a1: Variant;
                          kwNames, kwVals: TPyList; var res: Variant);
var code: Int64; i, nk: Integer; base: Variant; d: TPyDict; z: TPyComplex; b: TPyBytes; enc, err, kn: AnsiString;
begin
  code := pybtype_code(cb);
  nk := 0;
  if kwNames <> nil then nk := kwNames.count;
  if (code = PYBT_INT) and (n + nk = 2) and (n >= 1) then
  begin
    if nk = 0 then base := a1
    else if pystr_of(kwNames.at(0)) = 'base' then base := kwVals.at(0)
    else raise TypeError.Create('int() got an unexpected keyword argument ''' + pystr_of(kwNames.at(0)) + '''');
    if pyvartag(a0) <> 6 then
      raise TypeError.Create('int() can''t convert non-string with explicit base');
    res := pyint_parse_v(pystr_of(a0), Integer(pyvar_to_int(base)));
    Exit;
  end;
  if (code = PYBT_METHOD) and (nk = 0) and (n = 2) then
  begin
    PyBoundFuncNew(a0, a1, res);
    Exit;
  end;
  if (code = PYBT_COMPLEX) and (nk = 0) and (n = 2) and (pyvartag(a0) <> 7) and (pyvartag(a1) <> 7) then
  begin
    z := pycomplex_make(pyvar_to_float(a0), pyvar_to_float(a1));
    PyObjAsVar(z, res);
    PXXObjRelease(Pointer(z));
    Exit;
  end;
  { str(b, 'utf-8'), bytes(s, encoding='ascii') }
  if (code in [PYBT_STR, PYBT_BYTES, PYBT_BYTEARRAY]) and (n in [1, 2]) then
  begin
    enc := 'utf-8';
    err := 'strict';
    if n = 2 then enc := pystr_of(a1);
    for i := 0 to nk - 1 do
    begin
      kn := pystr_of(kwNames.at(i));
      if kn = 'encoding' then enc := pystr_of(kwVals.at(i))
      else if kn = 'errors' then err := pystr_of(kwVals.at(i))
      else raise TypeError.Create(pybtype_name(code) + '() got an unexpected keyword argument ''' + kn + '''');
    end;
    if code = PYBT_STR then
      res := pystr_decoded(a0, enc, err)
    else
    begin
      if code = PYBT_BYTES then b := bytes(a0, enc, err) else b := bytearray(a0, enc, err);
      PyObjAsVar(b, res);
      PXXObjRelease(Pointer(b));
    end;
    Exit;
  end;
  if ((code = PYBT_DICT) or pybtype_isdict(code)) and (nk > 0) and (n <= 1) or
     (code = PYBT_DEFDICT) and (n <= 2) then
  begin
    if n >= 1 then pybtype_call1(cb, a0, res) else pybtype_call0(cb, res);
    d := TPyDict(pyvarobj(res));
    if n = 2 then d.update(a1);
    for i := 0 to nk - 1 do d.store(kwNames.at(i), kwVals.at(i));
    Exit;
  end;
  if nk > 0 then
    raise TypeError.Create(pybtype_name(code) + '() takes no keyword arguments');
  raise TypeError.Create(pybtype_name(code) + ' expected at most 1 argument, got ' + pystr_of(Int64(n)));
end;

function pyvar_callv_kw(const cb: Variant; nPos: Integer;
                       const a0, a1, a2, a3: Variant;
                       kwNames, kwVals: TPyList): Variant;
{ A call carrying KEYWORD arguments through a callable value. The names could
  not be resolved at compile time -- that is the whole difficulty and why the
  call site sends them as strings -- so they are matched here against the
  callee's own parameter names out of its signature record.

  TWO carriers answer from a signature record now: the tag-8 pair, and the
  lifted bound-fn (a lambda or nested def taken as a value) which got its Sig in
  refactor-a-one-signature-record-for-every-callable-carrier. The shapes that
  still have no names get a NAMED refusal rather than a wrong answer -- a
  keyword silently dropped would bind the default and return something
  plausible, which is the failure mode worth avoiding most. }
var o: Pointer; lst: TPyList;
begin
  Result := pynone;
  if pyvartag(cb) in [0..6] then PyRaiseNotCallableV(cb);
  if pycallback_is(cb) then
  begin
    Result := pybound_pair_call_kw(Pointer(NativeInt(PPyRec(@cb)^.Payload)),
                                   nPos, a0, a1, a2, a3,
                                   pynone, pynone, pynone, pynone,
                                   kwNames, kwVals);
    Exit;
  end;
  if pybtype_is(cb) then begin PyBTypeCallArgs(cb, nPos, a0, a1, kwNames, kwVals, Result); Exit; end;
  o := PyCallableObj(cb);
  if (o <> nil) and pyboundfn_is(o) then
  begin
    Result := PyBoundFnCallKw(PBoundFnObj(o), nPos, a0, a1, a2, a3,
                              kwNames, kwVals);
    Exit;
  end;
  if pyclassref_is(cb) then
  begin
    PyClassRefNewKw(cb, nPos, a0, a1, a2, a3, kwNames, kwVals, Result);
    Exit;
  end;
  if (o = nil) and (PPyRec(@cb)^.VType = VT_NC_OBJECT) then
  begin
    lst := TPyList.Create;
    if nPos > 0 then lst.append(a0);
    if nPos > 1 then lst.append(a1);
    if nPos > 2 then lst.append(a2);
    if nPos > 3 then lst.append(a3);
    try
      if PyCallDunderL(cb, lst, kwNames, kwVals, Result) then Exit;
    finally
      lst.Free;
    end;
  end;
  raise TypeError.Create('a keyword argument through this kind of callable '
          + 'value is not supported yet (an interpreted closure still carries '
          + 'no parameter names)');
end;

function pyvar_callv_kw_star(const cb: Variant; args, kwNames, kwVals: TPyList): Variant;
{ `fn(*xs, k=v)` / `fn(*xs, **d)` through a callable VALUE: the positional
  count is a RUN-TIME fact (the star list), so the compile-time count
  pyvar_callv_kw takes is supplied here from the list. With no keyword in the
  end (an empty `**{}`) the call is the plain positional one, so a callable
  shape that carries no parameter names still works. Four positionals, the
  width pyvar_callv_kw has; past it a named refusal rather than dropping
  arguments. This is what `functools.partial`'s
  `self.func(*self.args, *args, **kw)` is made of. }
{ Past four positionals the two carriers whose keyword binders take eight --
  the {code, recv} pair and the lifted bound-fn -- are served directly; the
  frontend also routes a plain `f(a, b, c, d, e, k=v)` here for that reason.
  bug-n-a-keyword-argument-through-a-callable-value-is-refused-above-four-positionals }
var n: Integer; a: TPyBfnArgv; i: Integer; o: Pointer; cv: TPyCtorArgv;
begin
  n := args.count;
  if (n > 8) and (n <= 24) and pyclassref_is(cb) then
  begin
    Result := pynone;
    for i := 0 to n - 1 do cv[i] := args.at(i);
    PyClassRefNewKwV(cb, n, cv, kwNames, kwVals, Result);
    Exit;
  end;
  if n > 8 then
  begin
    if pycallback_is(cb) then
    begin
      Result := pybound_pair_call_list(Pointer(NativeInt(PPyRec(@cb)^.Payload)),
                                       args, kwNames, kwVals);
      Exit;
    end;
    Result := pynone;
    if PyCallDunderL(cb, args, kwNames, kwVals, Result) then Exit;
    o := PyCallableObj(cb);
    if (o <> nil) and pyboundfn_is(o) and (PBoundFnObj(o)^.Layout <> 0) then
    begin
      PXXObjRetain(o);
      try
        PyBoundFnCallLayout(PBoundFnObj(o), a, n, args, kwNames, kwVals, Result);
      finally
        PXXObjRelease(o);
      end;
      Exit;
    end;
    if ((kwNames = nil) or (kwNames.count = 0)) and
       (o <> nil) then
      if pyvar_wide_prelude(cb, n, args, Result) then Exit;
    raise TypeError.Create('a call through this kind of callable value '
            + 'takes at most 8 positional arguments, got '
            + pystr_of(Int64(n)));
  end;
  for i := 0 to 7 do
    if i < n then a[i] := args.at(i) else a[i] := pynone;
  if (kwNames = nil) or (kwNames.count = 0) then
  begin
    case n of
      0: Result := pyvar_callv0(cb);
      1: Result := pyvar_callv1(cb, a[0]);
      2: Result := pyvar_callv2(cb, a[0], a[1]);
      3: Result := pyvar_callv3(cb, a[0], a[1], a[2]);
      4: Result := pyvar_callv4(cb, a[0], a[1], a[2], a[3]);
      5: Result := pyvar_callv5(cb, a[0], a[1], a[2], a[3], a[4]);
      6: Result := pyvar_callv6(cb, a[0], a[1], a[2], a[3], a[4], a[5]);
      7: Result := pyvar_callv7(cb, a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    else
      Result := pyvar_callv8(cb, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    end;
    Exit;
  end;
  if n <= 4 then
  begin
    Result := pyvar_callv_kw(cb, n, a[0], a[1], a[2], a[3], kwNames, kwVals);
    Exit;
  end;
  if pycallback_is(cb) then
  begin
    Result := pybound_pair_call_kw(Pointer(NativeInt(PPyRec(@cb)^.Payload)),
                                   n, a[0], a[1], a[2], a[3],
                                   a[4], a[5], a[6], a[7], kwNames, kwVals);
    Exit;
  end;
  if PyCallDunderL(cb, args, kwNames, kwVals, Result) then Exit;
  o := PyCallableObj(cb);
  if (o <> nil) and pyboundfn_is(o) then
  begin
    Result := PyBoundFnCallKwV(PBoundFnObj(o), n, a, kwNames, kwVals);
    Exit;
  end;
  if pyclassref_is(cb) then
  begin
    for i := 0 to n - 1 do cv[i] := a[i];
    PyClassRefNewKwV(cb, n, cv, kwNames, kwVals, Result);
    Exit;
  end;
  raise TypeError.Create('a keyword argument through this kind of callable '
          + 'value is not supported past 4 positional arguments');
end;

function pyvar_callv_kw8(const cb: Variant; nPos: Integer;
                        const a0, a1, a2, a3, a4, a5, a6, a7: Variant;
                        kwNames, kwVals: TPyList): Variant;
{ pyvar_callv_kw for five to eight positional arguments }
var args: TPyList;
begin
  args := TPyList.Create;
  args.append(a0); args.append(a1); args.append(a2); args.append(a3); args.append(a4);
  if nPos > 5 then args.append(a5);
  if nPos > 6 then args.append(a6);
  if nPos > 7 then args.append(a7);
  try
    Result := pyvar_callv_kw_star(cb, args, kwNames, kwVals);
  finally
    PXXObjRelease(Pointer(args));
  end;
end;

function pyvar_callv1(const cb: Variant; const a0: Variant): Variant;
var o: Pointer; aLo, aHi: Int64; f1: TPyCallFn1; args: TPyList;
begin
  Result := pynone;
  if pycallback_is(cb) then begin Result := pybound_callv1(cb, a0); Exit; end;
  { a CLASS reached as a VALUE constructs — told apart by its own tag, which
    is the whole reason VT_CLASSREF exists (an untagged blob address is
    indistinguishable from the code address a plain def rides as, and this
    site would have jumped into the RTTI blob). }
  if pyclassref_is(cb) then begin PyClassRefNew(cb, 1, a0, pynone, pynone, pynone, Result); Exit; end;
  { a BUILTIN TYPE reached as a value CONVERTS — `text_type = str` then
    `text_type(x)`. Beside the class arm because it is the same concept: a type
    held as a value, called. bug-n-a-type-name-is-not-a-first-class-value }
  if pybtype_is(cb) then begin pybtype_call1(cb, a0, Result); Exit; end;
  if (PPyRec(@cb)^.VType = VT_NC_OBJECT) and PyCallDunder(cb, 1, a0, pynone, pynone, Result) then Exit;
  PyNotCallable(cb);
  o := PyCallableObj(cb);
  if PyClosureArityBad(o, 1, aLo, aHi) then PyRaiseArity(1, aLo, aHi);
  if PyBoundFnArityBad(o, 1, aLo, aHi) then PyBoundFnRaise(o, 1, aLo, aHi);
  if o <> nil then
  begin
    if pyclosure_is(o) then
    begin
      args := TPyList.Create;
      args.append(a0);
      PyCallClosureBody(PClosureObj(o)^.Cidx, args, Result);
      args.Free;
    end
    else pyboundfn_callvn(o, a0, pynone, pynone, 1, Result);
    Exit;
  end;
  f1 := TPyCallFn1(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f1(a0);
end;

function pyvar_callv2(const cb: Variant; const a0, a1: Variant): Variant;
var o: Pointer; aLo, aHi: Int64; f2: TPyCallFn2; args: TPyList;
begin
  Result := pynone;
  if pycallback_is(cb) then begin Result := pybound_callv2(cb, a0, a1); Exit; end;
  { a CLASS reached as a VALUE constructs — told apart by its own tag, which
    is the whole reason VT_CLASSREF exists (an untagged blob address is
    indistinguishable from the code address a plain def rides as, and this
    site would have jumped into the RTTI blob). }
  if pyclassref_is(cb) then begin PyClassRefNew(cb, 2, a0, a1, pynone, pynone, Result); Exit; end;
  if pybtype_is(cb) then begin PyBTypeCallArgs(cb, 2, a0, a1, nil, nil, Result); Exit; end;
  if (PPyRec(@cb)^.VType = VT_NC_OBJECT) and PyCallDunder(cb, 2, a0, a1, pynone, Result) then Exit;
  PyNotCallable(cb);
  o := PyCallableObj(cb);
  if PyClosureArityBad(o, 2, aLo, aHi) then PyRaiseArity(2, aLo, aHi);
  if PyBoundFnArityBad(o, 2, aLo, aHi) then PyBoundFnRaise(o, 2, aLo, aHi);
  if o <> nil then
  begin
    if pyclosure_is(o) then
    begin
      args := TPyList.Create;
      args.append(a0); args.append(a1);
      PyCallClosureBody(PClosureObj(o)^.Cidx, args, Result);
      args.Free;
    end
    else pyboundfn_callvn(o, a0, a1, pynone, 2, Result);
    Exit;
  end;
  f2 := TPyCallFn2(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f2(a0, a1);
end;

function pyvar_callv4(const cb: Variant; const a0, a1, a2, a3: Variant): Variant;
{ The FOUR-argument dispatcher. Arities past 3 used to keep the older lowering,
  which unboxes the callee and calls through the payload as a code ADDRESS —
  fine for a plain def, and a SEGFAULT for a lambda, whose value is a closure or
  bound-fn OBJECT that no tag guard there recognises. `q = lambda a,b,c,e: ...;
  q(1,2,3,4)` therefore jumped to the object pointer. A def bound to a name and
  called with four arguments always worked, which is what made the crash look
  like a lambda-arity problem rather than a missing dispatch.

  The interpreted closure has no arity limit — its arguments travel as a TPyList
  — so it is served exactly as at arity 3. The shapes whose bridges DO stop at
  three raise here instead of being handed a truncated argument list: dropping
  arguments silently is the failure mode this dispatcher exists to remove.
  bug-nilpy-a-four-parameter-lambda-segfaults-when-called }
var o: Pointer; aLo, aHi: Int64; f4: TPyCallFn4; args: TPyList;
begin
  Result := pynone;
  if pycallback_is(cb) then begin Result := pybound_callv4(cb, a0, a1, a2, a3); Exit; end;
  if pyclassref_is(cb) then begin PyClassRefNew(cb, 4, a0, a1, a2, a3, Result); Exit; end;
  PyNotCallable(cb);
  o := PyCallableObj(cb);
  if (o = nil) and (PPyRec(@cb)^.VType = VT_NC_OBJECT) then
  begin
    args := TPyList.Create;
    args.append(a0); args.append(a1); args.append(a2); args.append(a3);
    try
      if PyCallDunderL(cb, args, nil, nil, Result) then Exit;
    finally
      args.Free;
    end;
  end;
  if PyClosureArityBad(o, 4, aLo, aHi) then PyRaiseArity(4, aLo, aHi);
  if PyBoundFnArityBad(o, 4, aLo, aHi) then PyBoundFnRaise(o, 4, aLo, aHi);
  if o <> nil then
  begin
    if pyclosure_is(o) then
    begin
      args := TPyList.Create;
      args.append(a0); args.append(a1); args.append(a2); args.append(a3);
      PyCallClosureBody(PClosureObj(o)^.Cidx, args, Result);
      args.Free;
      Exit;
    end;
    { a LIFTED bound-fn: a nested def of four own parameters taken as a value }
    args := TPyList.Create;
    args.append(a0); args.append(a1); args.append(a2); args.append(a3);
    pyboundfn_call_wide(o, args, Result);
    args.Free;
    Exit;
  end;
  { a plain compiled code address — what the old lowering handled correctly }
  f4 := TPyCallFn4(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f4(a0, a1, a2, a3);
end;

function pyvar_callv3(const cb: Variant; const a0, a1, a2: Variant): Variant;
var o: Pointer; aLo, aHi: Int64; f3: TPyCallFn3; args: TPyList;
begin
  Result := pynone;
  if pycallback_is(cb) then begin Result := pybound_callv3(cb, a0, a1, a2); Exit; end;
  { a CLASS reached as a VALUE constructs — told apart by its own tag, which
    is the whole reason VT_CLASSREF exists (an untagged blob address is
    indistinguishable from the code address a plain def rides as, and this
    site would have jumped into the RTTI blob). }
  if pyclassref_is(cb) then begin PyClassRefNew(cb, 3, a0, a1, a2, pynone, Result); Exit; end;
  if pybtype_is(cb) then
    if pybtype_code(cb) = PYBT_TYPE then begin Result := pytype_made(a0, a1, a2); Exit; end;
  if (PPyRec(@cb)^.VType = VT_NC_OBJECT) and PyCallDunder(cb, 3, a0, a1, a2, Result) then Exit;
  PyNotCallable(cb);
  o := PyCallableObj(cb);
  if PyClosureArityBad(o, 3, aLo, aHi) then PyRaiseArity(3, aLo, aHi);
  if PyBoundFnArityBad(o, 3, aLo, aHi) then PyBoundFnRaise(o, 3, aLo, aHi);
  if o <> nil then
  begin
    if pyclosure_is(o) then
    begin
      args := TPyList.Create;
      args.append(a0); args.append(a1); args.append(a2);
      PyCallClosureBody(PClosureObj(o)^.Cidx, args, Result);
      args.Free;
    end
    else pyboundfn_callvn(o, a0, a1, a2, 3, Result);
    Exit;
  end;
  f3 := TPyCallFn3(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f3(a0, a1, a2);
end;

{ Everything a WIDE call (five to eight arguments) can be, except the one shape
  that needs a static arity: a plain compiled code address. Returns True when it
  has fully answered the call.

  The carriers that stop short of five get a NAMED refusal rather than a
  truncated argument list -- dropping arguments silently is the failure mode this
  whole dispatcher exists to remove, and it is the reason pyvar_callv4 raises for
  a lifted bound-fn instead of calling it with three. The interpreted closure has
  no arity limit at all, because its arguments already travel as a TPyList.

  `args` stays the CALLER'S -- this does not free it. }
function pyvar_wide_prelude(const cb: Variant; nargs: Integer; args: TPyList;
                           var res: Variant): Boolean;
var o: Pointer; aLo, aHi: Int64; i: Integer; av: TPyCtorArgv;
begin
  Result := True;
  { pycallback (the {code, recv} pair) is served by each rung itself, through
    pybound_callv5..8 -- it is the common carrier and the one that must work. }
  if pyclassref_is(cb) then
  begin
    for i := 0 to nargs - 1 do av[i] := args.at(i);
    PyClassRefNewV(cb, nargs, av, nil, res);
    Exit;
  end;
  PyNotCallable(cb);
  if PyCallDunderL(cb, args, nil, nil, res) then Exit;
  o := PyCallableObj(cb);
  if PyClosureArityBad(o, nargs, aLo, aHi) then PyRaiseArity(nargs, aLo, aHi);
  if PyBoundFnArityBad(o, nargs, aLo, aHi) then PyBoundFnRaise(o, nargs, aLo, aHi);
  if o <> nil then
  begin
    if pyclosure_is(o) then
    begin
      PyCallClosureBody(PClosureObj(o)^.Cidx, args, res);
      Exit;
    end;
    pyboundfn_call_wide(o, args, res);
    Exit;
  end;
  { a plain compiled code address: the caller's own indirect call }
  Result := False;
end;

function pyvar_callv5(const cb: Variant; const a0, a1, a2, a3, a4: Variant): Variant;
var args: TPyList; f5: TPyCallFn5; done: Boolean;
begin
  Result := pynone;
  { a {code, recv} PAIR -- what a plain def bound to a name becomes, and the
    carrier the lekkerzeilen wall turned out to be }
  if pycallback_is(cb) then begin Result := pybound_callv5(cb, a0, a1, a2, a3, a4); Exit; end;
  args := TPyList.Create;
  args.append(a0); args.append(a1); args.append(a2); args.append(a3);
  args.append(a4);
  done := pyvar_wide_prelude(cb, 5, args, Result);
  args.Free;
  if done then Exit;
  f5 := TPyCallFn5(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f5(a0, a1, a2, a3, a4);
end;

function pyvar_callv6(const cb: Variant; const a0, a1, a2, a3, a4, a5: Variant): Variant;
var args: TPyList; f6: TPyCallFn6; done: Boolean;
begin
  Result := pynone;
  { a {code, recv} PAIR -- what a plain def bound to a name becomes, and the
    carrier the lekkerzeilen wall turned out to be }
  if pycallback_is(cb) then begin Result := pybound_callv6(cb, a0, a1, a2, a3, a4, a5); Exit; end;
  args := TPyList.Create;
  args.append(a0); args.append(a1); args.append(a2); args.append(a3);
  args.append(a4); args.append(a5);
  done := pyvar_wide_prelude(cb, 6, args, Result);
  args.Free;
  if done then Exit;
  f6 := TPyCallFn6(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f6(a0, a1, a2, a3, a4, a5);
end;

function pyvar_callv7(const cb: Variant; const a0, a1, a2, a3, a4, a5, a6: Variant): Variant;
var args: TPyList; f7: TPyCallFn7; done: Boolean;
begin
  Result := pynone;
  { a {code, recv} PAIR -- what a plain def bound to a name becomes, and the
    carrier the lekkerzeilen wall turned out to be }
  if pycallback_is(cb) then begin Result := pybound_callv7(cb, a0, a1, a2, a3, a4, a5, a6); Exit; end;
  args := TPyList.Create;
  args.append(a0); args.append(a1); args.append(a2); args.append(a3);
  args.append(a4); args.append(a5); args.append(a6);
  done := pyvar_wide_prelude(cb, 7, args, Result);
  args.Free;
  if done then Exit;
  f7 := TPyCallFn7(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f7(a0, a1, a2, a3, a4, a5, a6);
end;

function pyvar_callv8(const cb: Variant; const a0, a1, a2, a3, a4, a5, a6, a7: Variant): Variant;
var args: TPyList; f8: TPyCallFn8; done: Boolean;
begin
  Result := pynone;
  { a {code, recv} PAIR -- what a plain def bound to a name becomes, and the
    carrier the lekkerzeilen wall turned out to be }
  if pycallback_is(cb) then begin Result := pybound_callv8(cb, a0, a1, a2, a3, a4, a5, a6, a7); Exit; end;
  args := TPyList.Create;
  args.append(a0); args.append(a1); args.append(a2); args.append(a3);
  args.append(a4); args.append(a5); args.append(a6); args.append(a7);
  done := pyvar_wide_prelude(cb, 8, args, Result);
  args.Free;
  if done then Exit;
  f8 := TPyCallFn8(Pointer(NativeInt(PPyRec(@cb)^.Payload)));
  Result := f8(a0, a1, a2, a3, a4, a5, a6, a7);
end;

function PyOwnIndexMeth(obj: Pointer): Boolean;
{ Is obj a list, tuple or deque whose index() is pylib's, not a subclass's? }
var cls, top: PClassRTTI;
begin
  Result := False;
  if not ((TObject(obj) is TPyList) or (TObject(obj) is TPyDeque)) then Exit;
  cls := GetInstanceRTTI(obj);
  top := cls;
  while (top <> nil) and (top^.NamePtr^ <> 'TPyList') and (top^.NamePtr^ <> 'TPyDeque') do
    top := PClassRTTI(top^.ParentRTTI);
  Result := (top <> nil) and (PyFindMethCI(cls, 'index') = PyFindMethCI(top, 'index'));
end;

{ s.update(xs, ys) and the other set methods that take any iterable. pylib
  declares them for sets, some under names of its own. }
function PySetMethodByName(l: TPyList; const name: AnsiString; args: TPyList; var res: Variant): Boolean;
var i, n, op: Integer; r, t, x: TPyList; b: Boolean; mi: PMethInfo;
begin
  Result := False;
  op := Pos(' ' + name + ' ', ' union intersection difference symmetric_difference update ' +
             'intersection_update difference_update symmetric_difference_update issubset issuperset isdisjoint ');
  if op = 0 then Exit;
  { a class over set may have its own }
  mi := PyFindMethCI(GetInstanceRTTI(Pointer(l)), name);
  if (mi <> nil) and ((mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0) then Exit;
  n := 0;
  if args <> nil then n := args.count;
  if (n <> 1) and ((Copy(name, 1, 2) = 'is') or (Copy(name, 1, 9) = 'symmetric')) then
    raise TypeError.Create(pytype_name_v(PyBoxObj(l)) + '.' + name + '() takes exactly one argument (' +
                           pystr_of(Int64(n)) + ' given)');
  Result := True;
  if Copy(name, 1, 2) = 'is' then
  begin
    x := pyset_of(args.at(0));
    if name = 'issubset' then b := l.issubset(x)
    else if name = 'issuperset' then b := l.issuperset(x)
    else b := l.isdisjoint(x);
    PXXObjRelease(Pointer(x));
    res := pyvar_of_bool(b);
    Exit;
  end;
  r := pyset_or(l, nil);
  for i := 0 to n - 1 do
  begin
    x := pyset_of(args.at(i));
    if (name = 'union') or (name = 'update') then t := pyset_or(r, x)
    else if Copy(name, 1, 12) = 'intersection' then t := pyset_and(r, x)
    else if Copy(name, 1, 10) = 'difference' then t := pyset_sub(r, x)
    else t := pyset_xor(r, x);
    PXXObjRelease(Pointer(x));
    PXXObjRelease(Pointer(r));
    r := t;
  end;
  if (name = 'update') or (Pos('_update', name) > 0) then
  begin
    l.clear;
    for i := 0 to r.count - 1 do l.add(r.at(i));
    res := pynone;
  end
  else
  begin
    r.FKind := l.FKind;
    PyObjAsVar(r, res);
  end;
  PXXObjRelease(Pointer(r));
end;

{ A method of an int or a float, called by name: a class of the program declares
  one as well. kwspec as in PyDynMethKw: a word per argument, '|' between. }
function PyNumMethodByName(const recv: Variant; const name: AnsiString; args: TPyList;
                           const kwspec: AnsiString; var res: Variant): Boolean;
var a, kw: TPyList; i, k, at, n: Integer; signedKw: Boolean; w, rest: AnsiString;
begin
  Result := False;
  if PPyRec(@recv)^.VType = 3 then
  begin
    if (name <> 'is_integer') and (name <> 'conjugate') and (name <> 'hex') and
       (name <> 'as_integer_ratio') then Exit;
  end
  else if (name <> 'to_bytes') and (name <> 'bit_length') and (name <> 'bit_count') and
          (name <> 'is_integer') and (name <> 'conjugate') and (name <> 'as_integer_ratio') then Exit;
  if (kwspec <> '') and ((name <> 'to_bytes') or (kwspec[1] = '>')) then Exit;
  a := TPyList.Create;
  kw := TPyList.Create;
  try
    signedKw := False;
    n := 0;
    if args <> nil then n := args.count;
    if name = 'to_bytes' then
    begin
      a.append(1);
      a.append('big');
      rest := kwspec;
      for i := 0 to n - 1 do
      begin
        k := Pos('|', rest);
        if k > 0 then begin w := Copy(rest, 1, k - 1); rest := Copy(rest, k + 1, Length(rest)); end
        else begin w := rest; rest := ''; end;
        at := i;
        if w = 'length' then at := 0
        else if w = 'byteorder' then at := 1
        else if w = 'signed' then at := 2
        else if w <> '' then raise TypeError.Create('to_bytes() got an unexpected keyword argument ''' + w + '''');
        if at < 2 then a.put(at, args.at(i))
        else signedKw := pyvar_to_bool(args.at(i));
      end;
    end
    else if n > 0 then
      raise TypeError.Create(PyVarTypeNameOf(recv) + '.' + name + '() takes no arguments (' + pystr_of(Int64(n)) + ' given)');
    PyEvalMethodOn(recv, name, a, kw, signedKw, res);
    Result := True;
  finally
    a.Free;
    kw.Free;
  end;
end;

function PyDynMethL(const recv: Variant; const name, kwspec: AnsiString;
                    args: TPyList): Variant;
{ The worker behind pydyn_methl AND behind pydyn_meth0..4. See the interface
  block for why it exists.

  The VType 7 test is the whole receiver check: a NilPy instance, a TPyList, a
  TPyDict and a pyeval closure are all VT_OBJECT, so a dynamically dispatched
  `.append` on a list resolves through exactly the same lookup as a user
  method -- pylib's containers ARE classes with RTTI. An int or a str receiver
  is not an object: a str goes to PyStrMethodByName, anything else gets
  CPython's message naming its type. }
var
  obj: Pointer;
  cls: PClassRTTI;
  mi: PMethInfo;
  kwNames, kn, kv, posArgs: TPyList;
  res, cb: Variant;
  pa: array[0..3] of Variant;
  i, cut, nargs, first, nPos: Integer;
  rest: AnsiString;
  i1, i2: Int64;
  isCls, isFn, found: Boolean;
  fake: Pointer;
begin
  Result := pynone;
  nargs := 0;
  if args <> nil then nargs := args.count;
  obj := nil;
  if PPyRec(@recv)^.VType = 7 then
    obj := Pointer(NativeInt(PPyRec(@recv)^.Payload));
  { `self.val.cache_clear()`: a bound method answers with its function's }
  if (obj <> nil) and (Copy(name, 1, 2) <> '__') then
    if pybuiltinmeth_is(obj) then
      if pyvartag(TPyBuiltinMethod(obj).FFunc) <> 0 then
      begin
        Result := PyDynMethL(TPyBuiltinMethod(obj).FFunc, name, kwspec, args);
        Exit;
      end;
  { its range has defaults, which a call through the class record does not know }
  if (obj <> nil) and (name = 'index') and (kwspec = '') and (nargs in [1, 2]) then
    if PyOwnIndexMeth(obj) then
    begin
      PyIndexBounds(args, i1, i2);
      if TObject(obj) is TPyDeque then Result := Int64(TPyDeque(obj).index(args.at(0), i1, i2))
      else Result := Int64(TPyList(obj).index(args.at(0), i1, i2));
      Exit;
    end;
  if (obj <> nil) and (kwspec = '') and (TObject(obj) is TPyList) and
     (TPyList(obj).FKind in [PYSEQ_SET, PYSEQ_FROZENSET]) then
    if PySetMethodByName(TPyList(obj), name, args, Result) then Exit;
  { A None receiver reaches here as VT_NULL, not as a nil-payload object, and
    either way there is no class to look in. PyVarTypeNameOf answers
    'NoneType' for it, which is the name CPython puts in this message. }
  { `cls.__new__(cls)` — a CLASS is the receiver, not an instance, so the
    VType 7 test above leaves obj nil and the message below reports
    `'type' object has no attribute '__new__'`. True about the lookup and a
    false lead about the language: __new__ is not a method anyone declares,
    it is the allocator.

    The CLASS TO BUILD IS THE ARGUMENT, not the receiver — CPython's
    `A.__new__(B)` makes a B — and the two are only the same because every
    real call site writes `cls.__new__(cls)`. Falling back to the receiver
    when no argument is given matches CPython refusing the zero-argument form
    with a message about the missing argument rather than crashing.

    Surplus arguments are accepted and IGNORED, which is CPython's rule
    whenever __init__ is overridden — and it always is here, since a class
    with no __init__ has no fields for __new__ to leave unset. }
  if (obj = nil) and (PPyRec(@recv)^.VType = 11) and (name = '__new__') then
  begin
    if (args <> nil) and (nargs >= 1) then
      Result := PyClassRefNewRaw(args.at(0))
    else
      Result := PyClassRefNewRaw(recv);
    Exit;
  end;
  { `t.upper("ab")`, t = str: the type's function, which takes the object }
  if (PPyRec(@recv)^.VType = 13) and (kwspec = '') then
  begin
    posArgs := args;
    if posArgs = nil then posArgs := TPyList.Create;
    kn := TPyList.Create;
    kv := TPyList.Create;
    try
      Result := pyvar_callv_kw_star(pydynattr_get_n(recv, name), posArgs, kn, kv);
    finally
      kn.Free;
      kv.Free;
      if args = nil then posArgs.Free;
    end;
    Exit;
  end;
  { a str: its method by name. A user class with a method of the same name
    brings the call here when a subclass overrides it with other parameters. }
  if (PPyRec(@recv)^.VType in [5, 6]) and (kwspec = '') then
  begin
    posArgs := args;
    if posArgs = nil then posArgs := TPyList.Create;
    if PyStrMethodByName(pystr_of(recv), name, posArgs, Result) then
    begin
      if args = nil then posArgs.Free;
      Exit;
    end;
    if args = nil then posArgs.Free;
  end;
  if (PPyRec(@recv)^.VType in [1, 2, 3, 4]) or (PPyRec(@recv)^.VType = 8193) then
    if PyNumMethodByName(recv, name, args, kwspec, Result) then Exit;
  if (kwspec = '') and (PPyRec(@recv)^.VType in [1, 2, 3, 4]) or (PPyRec(@recv)^.VType = 8193) then
    if PyDunderByName(recv, name, args, Result) then Exit;
  { `f.reset()`, a function's attribute }
  isFn := False;
  if PPyRec(@recv)^.VType in [8, 9, 10, 12] then isFn := pydynattr_has_v(recv, name);
  if (obj = nil) and (PPyRec(@recv)^.VType <> 11) and not isFn and
     not ((kwspec <> '') and (PPyRec(@recv)^.VType in [5, 6])) then
    raise AttributeError.Create('''' + PyVarTypeNameOf(recv) +
      ''' object has no attribute ''' + name + '''');

  { kwspec's fields are parallel to args -- '' for a positional slot. Split
    once, here, for both the method arm and the callable-field arm below. }
    kwNames := nil;
    if kwspec <> '' then
    begin
      kwNames := TPyList.Create;
      rest := kwspec;
      { '>' = the fields name the LAST arguments only: a call that also has a
        *unpack, whose length the frontend could not know. Pad the front with
        positional slots now that the list is built. }
      first := 0;
      if rest[1] = '>' then
      begin
        rest := Copy(rest, 2, Length(rest) - 1);
        first := nargs - 1;
        for i := 1 to Length(rest) do
          if rest[i] = '|' then Dec(first);
        if first < 0 then first := 0;
        for i := 0 to first - 1 do kwNames.append('');
      end;
      for i := first to nargs - 1 do
      begin
        cut := Pos('|', rest);
        if cut > 0 then
        begin
          kwNames.append(Copy(rest, 1, cut - 1));
          rest := Copy(rest, cut + 1, Length(rest) - cut);
        end
        else
        begin
          kwNames.append(rest);
          rest := '';
        end;
      end;
    end;
  if (obj = nil) and (PPyRec(@recv)^.VType in [5, 6]) then
  begin
    posArgs := PyStrKwArgs(name, args, kwNames);
    try
      if (posArgs = nil) or not PyStrMethodByName(pystr_of(recv), name, posArgs, Result) then
        raise AttributeError.Create('''' + PyVarTypeNameOf(recv) +
          ''' object has no attribute ''' + name + '''');
    finally
      if posArgs <> nil then PXXObjRelease(Pointer(posArgs));
      kwNames.Free;
    end;
    Exit;
  end;
  mi := nil;
  isCls := (obj = nil) and not isFn;
  if isFn then cls := nil
  else if isCls then
  begin
    { a class: its static and class methods, looked up as an instance's are,
      through a word that names its VMT }
    cls := PClassRTTI(Pointer(NativeInt(PPyRec(@recv)^.Payload)));
    fake := cls^.VMTPtr;
    obj := @fake;
  end
  else
  begin
    cls := GetInstanceRTTI(obj);
    if (kwspec = '') and (Copy(name, 1, 2) = '__') then
      if PyFindMethCI(cls, name) = nil then
        if PyDunderByName(recv, name, args, Result) then Exit;
  end;
  if cls <> nil then mi := PyFindMethCI(cls, name);
  if isCls and (mi <> nil) and ((mi^.Flags and 4) = 0) then mi := nil;
  { A method that COLLECTS (`*args`, `**kwargs`): PyHostCall fills slots one for
    one and would hand the first surplus argument over as the tuple. The bound
    value knows how to pack, so the call goes through that. }
  if isFn or isCls and (mi = nil) or
     (mi <> nil) and
     (((mi^.Flags shr 8) and 255 <> 0) or
      (PySigKwSlot(PyMethSig(mi, Integer(mi^.Arity) - 1)) >= 0)) then
  begin
    found := False;
    if isCls and (mi <> nil) then cb := PyBindMethOf(obj, name, found);
    if not found then cb := pydynattr_get_v(recv, name);
    posArgs := TPyList.Create;
    kn := TPyList.Create;
    kv := TPyList.Create;
    try
      for i := 0 to nargs - 1 do
        if (kwNames <> nil) and (pystr_of(kwNames.at(i)) <> '') then
        begin
          kn.append(kwNames.at(i));
          kv.append(args.at(i));
        end
        else
          posArgs.append(args.at(i));
      Result := pyvar_callv_kw_star(cb, posArgs, kn, kv);
    finally
      posArgs.Free;
      kn.Free;
      kv.Free;
      if kwNames <> nil then kwNames.Free;
    end;
    Exit;
  end;
  if mi <> nil then
  begin
    { PyHostCall marshals every parameter/return shape the RTTI records and
      halts if the method is absent -- which is why the lookup above is a
      GUARD and not a duplicate: it is what turns "absent" into a Python
      exception instead of a process exit. }
    { args arrives BUILT. It used to be assembled here out of a0..a3, which is
      the whole reason the entry points were a ladder — PyHostCall has always
      taken a list. }
    { kwspec's fields are parallel to args -- '' for a positional slot, which is
      exactly what PyHostCall's binder skips. Split here rather than at the call
      site so the emitted code carries one string constant per call. }
    { A DICT RECEIVER's keyword run is KEYS, not parameter names, and this is
      the only place that knows which the receiver is. `d.update(a=1)` names a
      KEY; PyBindHostKwArgs below would look for a PARAMETER called `a` on
      TPyDict.update and refuse with `host method update has no parameter named
      a`, which is a true statement about the wrong question.

      The frontend used to answer this by claiming the TPyDict.update overload
      at parse time for EVERY keyword call to a method named `update` on a
      receiver it could not type — which broke every user class with an
      `update` taking keywords. Decided here instead, by the receiver's own
      class, exactly as CPython does it.

      Positional slots (an empty name in kwNames) keep dict.update's other
      meaning — a mapping or an iterable of pairs — so `d.update(m, c=2)`
      merges `m` and then stores `c`, in the order written.
      bug-n-a-keyword-call-to-update-on-a-dynamic-receiver-is-routed-to-dict-update }
    if (kwNames <> nil) and ((name = 'update') or (name = 'subtract')) and (TObject(obj) is TPyDict) then
    begin
      if name = 'update' then PyDictUpdateKw(TPyDict(obj), args, kwNames)
      else PyCounterSubtractKw(TPyDict(obj), args, kwNames);
      kwNames.Free;
      Result := pynone;
      Exit;
    end;
    res := pynone;
    PyHostCall(obj, name, args, kwNames, res);
    { args is the CALLER's — the arity rungs free the list they built. }
    if kwNames <> nil then kwNames.Free;
    Result := res;
    Exit;
  end;

  { raises AttributeError on a genuine miss -- after the split above, so the
    split list is released on the way out }
  try
    { a name its table has and no method answers: the value would come back here }
    PyNoSuchMeth(obj, recv, name);
    cb := pydynattr_get(obj, name);
  except
    if kwNames <> nil then kwNames.Free;
    raise;
  end;
  { A CALLABLE FIELD with keywords goes through pyvar_callv_kw, which binds
    them by NAME against the callable's own signature record (a def, a lambda,
    a class value) and refuses a carrier that has none. The leading ''
    fields are the positional arguments.
    bug-n-a-keyword-argument-through-a-callable-field-is-refused }
  if kwNames <> nil then
  begin
    nPos := 0;
    while (nPos < nargs) and (pystr_of(kwNames.at(nPos)) = '') do Inc(nPos);
    kn := TPyList.Create;
    kv := TPyList.Create;
    for i := nPos to nargs - 1 do
    begin
      kn.append(kwNames.at(i));
      kv.append(args.at(i));
    end;
    kwNames.Free;
    if nPos > 4 then
    begin
      kwNames := TPyList.Create;                 { the positional ones }
      for i := 0 to nPos - 1 do kwNames.append(args.at(i));
      try
        Result := pyvar_callv_kw_star(cb, kwNames, kn, kv);
      finally
        PXXObjRelease(Pointer(kwNames)); kn.Free; kv.Free;
      end;
      Exit;
    end;
    for i := 0 to 3 do
      if i < nPos then pa[i] := args.at(i) else pa[i] := pynone;
    try
      Result := pyvar_callv_kw(cb, nPos, pa[0], pa[1], pa[2], pa[3], kn, kv);
    finally
      kn.Free;
      kv.Free;
    end;
    Exit;
  end;
  { The ladder reaches EIGHT, and this arm stopped at four because it was
    written while the ladder did. "past four it has no rung" was true at
    95e7eb26e and stopped being true later the SAME DAY at 2b7068dd7, which
    added pyvar_callv5..8 for the star-unpack path and did not revisit this
    case — so the cap here was a stale comment rather than a decision, and the
    refusal fired with four working rungs sitting underneath it.

    EIGHT is structural, not a preference: a callable value is called through
    its code address, an indirect call needs a static arity, and the four
    carrier families each have their own function-pointer type, so the arms
    have to be enumerated. An interpreted closure has no limit at all — its
    arguments already travel as a list and pyvar_wide_prelude serves it from
    that list inside each rung, so it never reaches the `else`.

    Past eight is refused by name AND with the count rather than truncated:
    pyvar_callv8 would drop the rest and return a plausible wrong value, the
    same silent-truncation trade the method arm's own cap was written to
    avoid. }
  case nargs of
    0: Result := pyvar_callv0(cb);
    1: Result := pyvar_callv1(cb, args.at(0));
    2: Result := pyvar_callv2(cb, args.at(0), args.at(1));
    3: Result := pyvar_callv3(cb, args.at(0), args.at(1), args.at(2));
    4: Result := pyvar_callv4(cb, args.at(0), args.at(1), args.at(2), args.at(3));
    5: Result := pyvar_callv5(cb, args.at(0), args.at(1), args.at(2), args.at(3),
                              args.at(4));
    6: Result := pyvar_callv6(cb, args.at(0), args.at(1), args.at(2), args.at(3),
                              args.at(4), args.at(5));
    7: Result := pyvar_callv7(cb, args.at(0), args.at(1), args.at(2), args.at(3),
                              args.at(4), args.at(5), args.at(6));
    8: Result := pyvar_callv8(cb, args.at(0), args.at(1), args.at(2), args.at(3),
                              args.at(4), args.at(5), args.at(6), args.at(7));
  else
    raise TypeError.Create(name + '() is dispatched at run time through a '
      + 'callable attribute, which takes at most 8 arguments, got '
      + pystr_of(Int64(nargs)));
  end;
end;

{ The ladder, kept as wrappers over the list form above: they are a public
  interface, and nothing establishes that no program calls them. Each owns the
  list it builds. }
{ The COMMON dynamic call, made directly. PyDynMethN used to build a TPyList
  of the arguments (an allocation, a growth, a retain per argument), hand it to
  PyDynMethL, which looked the method up, and on to PyHostCall, which looked it
  up AGAIN, copied every argument into a local Variant (another retain), called,
  and released the lot. For the shape almost every NilPy method has -- found on
  the receiver's class, called at exactly its arity, every parameter a Variant,
  returning a Variant, nothing or a Double -- none of that does anything: the
  caller's own `const` Variants are what a statically typed call would pass, by
  address, and the thunk is the same one PyHostCall picks. Measured at 18% of
  lekkerzeilen's frame. Anything else answers False and takes the full path
  unchanged: keywords, typed parameters, the other return kinds, a callable field, a
  missing method and every error message. }
function PyDynMethFast(const recv: Variant; const name: AnsiString; nargs: Integer;
                       const a0, a1, a2, a3: Variant; var res: Variant): Boolean;
var obj: Pointer; cls: PClassRTTI; mi: PMethInfo; pk: PInt64; rk: Int64;
    i, n: Integer; code: Pointer; sig: Pointer; ap: array[0..3] of Pointer;
    vf0: TVFn0; vf1: TVFn1; vf2: TVFn2; vf3: TVFn3; vf4: TVFn4;
    vp0: TVPr0; vp1: TVPr1; vp2: TVPr2; vp3: TVPr3; vp4: TVPr4;
    df0: TDFn0; df1: TDFn1; df2: TDFn2; df3: TDFn3; df4: TDFn4;
    if0: TAIFn0; if1: TAIFn1; if2: TAIFn2; if3: TAIFn3; if4: TAIFn4;
    sf0: TASFn0; sf1: TASFn1; sf2: TASFn2; sf3: TASFn3; sf4: TASFn4;
    ret: Int64; str_: AnsiString;
begin
  Result := False;
  if PPyRec(@recv)^.VType <> 7 then Exit;
  obj := Pointer(NativeInt(PPyRec(@recv)^.Payload));
  if obj = nil then Exit;
  cls := GetInstanceRTTI(obj);
  if cls = nil then Exit;
  mi := PyFindMethCI(cls, name);
  if mi = nil then Exit;
  n := Integer(mi^.Arity) - 1;
  if (nargs > n) or (n > 4) then Exit;
  pk := PInt64(mi^.ParamKinds);
  if pk = nil then Exit;
  for i := 1 to n do
    if pk[i] <> TK_VARIANT then Exit;
  { The arguments by ADDRESS: the caller's own for the ones it passed, the
    signature's stored default for each trailing one it left out -- the same
    value pysig_fill_defaults would append, and the same object CPython passes
    (a mutable default is shared there too). `canopy.at(x, z)` against
    `at(self, x, z, outside=None)` is the hot call this exists for. }
  ap[0] := @a0; ap[1] := @a1; ap[2] := @a2; ap[3] := @a3;
  sig := nil;
  if (mi^.Flags and RTTI_METH_FLAG_HASSIG) <> 0 then sig := Pointer(NativeInt(pk[2 * (n + 1)]));
  if (nargs > 0) and (sig <> nil) then
    if nargs > PySigPosMax(sig) then Exit;
  if nargs < n then
  begin
    if sig = nil then Exit;
    for i := nargs to n - 1 do
    begin
      ap[i] := pysig_default_slot(sig, i);
      if ap[i] = nil then Exit;
    end;
  end;
  if (mi^.Flags and 4) <> 0 then obj := Pointer(cls);
  rk := mi^.RetKind;
  code := mi^.Code;
  if (rk = 6) or (rk = 13) or (rk = 1) or (rk = 2) or (rk = 3) then
  begin
    { an object, a number, a truth value: in a register. Boxed as PyHostCall
      does it, an object of a NilPy def arriving with its reference. }
    ret := 0;
    case n of
      0: begin if0 := TAIFn0(code); ret := if0(obj); end;
      1: begin if1 := TAIFn1(code); ret := if1(obj, ap[0]); end;
      2: begin if2 := TAIFn2(code); ret := if2(obj, ap[0], ap[1]); end;
      3: begin if3 := TAIFn3(code); ret := if3(obj, ap[0], ap[1], ap[2]); end;
      4: begin if4 := TAIFn4(code); ret := if4(obj, ap[0], ap[1], ap[2], ap[3]); end;
    end;
    ret := PyNarrowRet(ret, rk);
    if rk = 6 then
    begin
      res := MakeNone;
      PPyRec(@res)^.VType := 7; PPyRec(@res)^.Payload := ret;
      if ret = 0 then PPyRec(@res)^.VType := 0;      { a None in the slot of a class }
      if (mi^.Flags and RTTI_METH_FLAG_HASSIG) = 0 then PXXObjRetain(Pointer(NativeInt(ret)));
    end
    else if rk = 2 then res := pyvar_of_bool(ret <> 0)
    else res := pyvar_of_int(ret);
    Result := True;
    Exit;
  end;
  if rk = TK_ANSISTR then
  begin
    case n of
      0: begin sf0 := TASFn0(code); str_ := sf0(obj); end;
      1: begin sf1 := TASFn1(code); str_ := sf1(obj, ap[0]); end;
      2: begin sf2 := TASFn2(code); str_ := sf2(obj, ap[0], ap[1]); end;
      3: begin sf3 := TASFn3(code); str_ := sf3(obj, ap[0], ap[1], ap[2]); end;
      4: begin sf4 := TASFn4(code); str_ := sf4(obj, ap[0], ap[1], ap[2], ap[3]); end;
    end;
    res := MakeStr(str_);
    Result := True;
    Exit;
  end;
  { All passed: the caller's own Variants, by address, as a static call
    passes them. Only a call that left defaults out goes through ap[], whose
    dereference the managed-arg lowering copies. }
  if nargs = n then
  begin
    if rk = TK_VARIANT then
    begin
      case n of
        0: begin vf0 := TVFn0(code); res := vf0(obj); end;
        1: begin vf1 := TVFn1(code); res := vf1(obj, a0); end;
        2: begin vf2 := TVFn2(code); res := vf2(obj, a0, a1); end;
        3: begin vf3 := TVFn3(code); res := vf3(obj, a0, a1, a2); end;
        4: begin vf4 := TVFn4(code); res := vf4(obj, a0, a1, a2, a3); end;
      end;
    end
    else if rk = 0 then
    begin
      case n of
        0: begin vp0 := TVPr0(code); vp0(obj); end;
        1: begin vp1 := TVPr1(code); vp1(obj, a0); end;
        2: begin vp2 := TVPr2(code); vp2(obj, a0, a1); end;
        3: begin vp3 := TVPr3(code); vp3(obj, a0, a1, a2); end;
        4: begin vp4 := TVPr4(code); vp4(obj, a0, a1, a2, a3); end;
      end;
      res := MakeNone;
    end
    else if rk = TK_DOUBLE then
    begin
      case n of
        0: begin df0 := TDFn0(code); res := MakeFloat(df0(obj)); end;
        1: begin df1 := TDFn1(code); res := MakeFloat(df1(obj, a0)); end;
        2: begin df2 := TDFn2(code); res := MakeFloat(df2(obj, a0, a1)); end;
        3: begin df3 := TDFn3(code); res := MakeFloat(df3(obj, a0, a1, a2)); end;
        4: begin df4 := TDFn4(code); res := MakeFloat(df4(obj, a0, a1, a2, a3)); end;
      end;
    end
    else
      Exit;
  end
  else
  begin
    if rk = TK_VARIANT then
    begin
      case n of
        0: begin vf0 := TVFn0(code); res := vf0(obj); end;
        1: begin vf1 := TVFn1(code); res := vf1(obj, PVariant(ap[0])^); end;
        2: begin vf2 := TVFn2(code); res := vf2(obj, PVariant(ap[0])^, PVariant(ap[1])^); end;
        3: begin vf3 := TVFn3(code); res := vf3(obj, PVariant(ap[0])^, PVariant(ap[1])^, PVariant(ap[2])^); end;
        4: begin vf4 := TVFn4(code); res := vf4(obj, PVariant(ap[0])^, PVariant(ap[1])^, PVariant(ap[2])^, PVariant(ap[3])^); end;
      end;
    end
    else if rk = 0 then
    begin
      case n of
        0: begin vp0 := TVPr0(code); vp0(obj); end;
        1: begin vp1 := TVPr1(code); vp1(obj, PVariant(ap[0])^); end;
        2: begin vp2 := TVPr2(code); vp2(obj, PVariant(ap[0])^, PVariant(ap[1])^); end;
        3: begin vp3 := TVPr3(code); vp3(obj, PVariant(ap[0])^, PVariant(ap[1])^, PVariant(ap[2])^); end;
        4: begin vp4 := TVPr4(code); vp4(obj, PVariant(ap[0])^, PVariant(ap[1])^, PVariant(ap[2])^, PVariant(ap[3])^); end;
      end;
      res := MakeNone;
    end
    else if rk = TK_DOUBLE then
    begin
      case n of
        0: begin df0 := TDFn0(code); res := MakeFloat(df0(obj)); end;
        1: begin df1 := TDFn1(code); res := MakeFloat(df1(obj, PVariant(ap[0])^)); end;
        2: begin df2 := TDFn2(code); res := MakeFloat(df2(obj, PVariant(ap[0])^, PVariant(ap[1])^)); end;
        3: begin df3 := TDFn3(code); res := MakeFloat(df3(obj, PVariant(ap[0])^, PVariant(ap[1])^, PVariant(ap[2])^)); end;
        4: begin df4 := TDFn4(code); res := MakeFloat(df4(obj, PVariant(ap[0])^, PVariant(ap[1])^, PVariant(ap[2])^, PVariant(ap[3])^)); end;
      end;
    end
    else
      Exit;
  end;
  Result := True;
end;

function PyDynMethStaged(const recv: Variant; const name, kwspec: AnsiString; nargs: Integer;
                         const a0, a1, a2, a3: Variant; var res: Variant): Boolean;
{ The same for a method with *args, **kw or keyword parameters, and for a call
  that passes keywords. }
var obj: Pointer; cls: PClassRTTI; mi: PMethInfo; kn, kv: TPyList; n, i, p, np: Integer;
begin
  Result := False;
  if PPyRec(@recv)^.VType <> 7 then Exit;
  obj := Pointer(NativeInt(PPyRec(@recv)^.Payload));
  if obj = nil then Exit;
  cls := GetInstanceRTTI(obj);
  if cls = nil then Exit;
  mi := PyFindMethCI(cls, name);
  if mi = nil then Exit;
  if kwspec = '' then
  begin
    Result := PyMethCallStaged(obj, mi, nargs, a0, a1, a2, a3, nil, nil, res);
    Exit;
  end;
  if (kwspec[1] = '>') or (nargs = 0) then Exit;
  np := 0;                       { an empty field is a positional one }
  while (np < Length(kwspec)) and (kwspec[np + 1] = '|') do Inc(np);
  if np >= nargs then Exit;
  kn := TPyList.Create;
  kv := TPyList.Create;
  try
    p := np + 1;
    for n := np to nargs - 1 do
    begin
      i := p;
      while (i <= Length(kwspec)) and (kwspec[i] <> '|') do Inc(i);
      if i = p then Exit;        { a positional one behind a keyword: *more }
      kn.append(Copy(kwspec, p, i - p));
      case n of
        0: kv.append(a0);
        1: kv.append(a1);
        2: kv.append(a2);
        3: kv.append(a3);
      end;
      p := i + 1;
    end;
    Result := PyMethCallStaged(obj, mi, np, a0, a1, a2, a3, kn, kv, res);
  finally
    kn.Free;
    kv.Free;
  end;
end;

function PyDynMethN(const recv: Variant; const name, kwspec: AnsiString;
                    nargs: Integer; const a0, a1, a2, a3: Variant): Variant;
var args: TPyList;
begin
  if (kwspec = '') and PyDynMethFast(recv, name, nargs, a0, a1, a2, a3, Result) then Exit;
  if PyDynMethStaged(recv, name, kwspec, nargs, a0, a1, a2, a3, Result) then Exit;
  args := TPyList.Create;
  if nargs > 0 then args.append(a0);
  if nargs > 1 then args.append(a1);
  if nargs > 2 then args.append(a2);
  if nargs > 3 then args.append(a3);
  Result := PyDynMethL(recv, name, kwspec, args);
  args.Free;
end;

{ `with cm:`. Something that is no context manager says so before any of it runs. }
function pywith_enter(const cm: Variant): Variant;
var cls: PClassRTTI; why: AnsiString;
begin
  cls := nil;
  if (pyvartag(cm) = 7) and (pyvarobj(cm) <> nil) then cls := GetInstanceRTTI(pyvarobj(cm));
  why := ' (missed __exit__ method)';
  if (cls <> nil) and (PyFindMethCI(cls, '__exit__') <> nil) then
    if PyFindMethCI(cls, '__enter__') <> nil then why := '' else why := ' (missed __enter__ method)';
  if (why <> '') and ((cls = nil) or not (pydynattr_has(pyvarobj(cm), '__enter__') and
                                          pydynattr_has(pyvarobj(cm), '__exit__'))) then
    raise TypeError.Create('''' + pytype_name_v(cm) + ''' object does not support the context manager protocol' + why);
  Result := PyDynMethN(cm, '__enter__', '', 0, cm, cm, cm, cm);
end;

function pydyn_methl(const recv: Variant; const name, kwspec: AnsiString;
                     args: TPyList): Variant;
begin
  Result := PyDynMethL(recv, name, kwspec, args);
end;

procedure PyStreamWrite(const target: Variant; const s: AnsiString);
var a: TPyList; r, v: Variant; n: Int64;
begin
  if pyvartag(target) = 0 then Exit;                 { None: nothing is written }
  if (pyvartag(target) = 7) and (TObject(pyvarobj(target)) is TPyFile) and
     not PyFileOwnWrite(TPyFile(pyvarobj(target))) then
  begin
    n := TPyFile(pyvarobj(target)).write(s);
    Exit;
  end;
  a := TPyList.Create;
  try
    v := s;
    a.append(v);
    r := PyDynMethL(target, 'write', '', a);
  finally
    a.Free;
  end;
end;

procedure pysys_assign(fd: Int64; const v: Variant);
begin
  PySysWriteHook := @PyStreamWrite;
  pysys_put(fd, v);
end;

function PyPrintOpt(const v: Variant; const name, dflt: AnsiString): AnsiString;
begin
  if pyvartag(v) = 0 then Result := dflt
  else if pyvar_is_strtag(v) then Result := pystr_of(v)
  else raise TypeError.Create(name + ' must be None or a string, not ' + pytype_name_v(v));
end;

function pydc_post(const v: Variant): Variant;
{ Its arguments are the InitVars, kept in fields `_pxx_iv_NAME`, a base's first. }
var c: PClassRTTI; chain: array[0..63] of PClassRTTI; n, i, j: Integer; f: PFieldInfo; l: TPyList; ok: Boolean;
begin
  Result := v;
  c := PClassRTTI(GetInstanceRTTI(pyvarobj(v)));
  if PyFindMethCI(c, '__post_init__') = nil then Exit;
  n := 0;
  while (c <> nil) and (n < 64) do begin chain[n] := c; Inc(n); c := PClassRTTI(c^.ParentRTTI); end;
  l := TPyList.create;
  for i := n - 1 downto 0 do
  begin
    f := chain[i]^.FieldsPtr;
    for j := 0 to Integer(chain[i]^.FieldCount) - 1 do
      if Copy(f[j].NamePtr^, 1, 8) = '_pxx_iv_' then l.append(PyBoxByKind(Pointer(NativeInt(pyvarobj(v)) + NativeInt(f[j].Offset)), f[j].TypeKind, ok));
  end;
  PyDynMethL(v, '__post_init__', '', l);
end;

procedure pyprint_to(args: TPyList; const sep, end_, dest: Variant);
var i, n: Integer; se, en: AnsiString; target: Variant;
begin
  se := PyPrintOpt(sep, 'sep', ' ');
  en := PyPrintOpt(end_, 'end', #10);
  target := dest;
  if (pyvartag(dest) = 0) and PySysMoved[1] then
  begin
    target := PySysObj[1];
    if pyvartag(target) = 0 then Exit;
  end;
  if (pyvartag(target) = 0) or
     ((pyvartag(target) = 7) and (TObject(pyvarobj(target)) is TPyFile) and
      not PyFileOwnWrite(TPyFile(pyvarobj(target)))) then
  begin
    { a stream of ours: one write }
    if pyvartag(target) = 0 then n := pystdout_write(pyprint_text(args, se, en))
    else PyStreamWrite(target, pyprint_text(args, se, en));
    Exit;
  end;
  { an object of the program's sees the pieces, as from CPython }
  for i := 0 to args.count - 1 do
  begin
    if i > 0 then PyStreamWrite(target, se);
    PyStreamWrite(target, pyvar_print_of(args.at(i)));
  end;
  PyStreamWrite(target, en);
end;

function pydyn_methd(const recv: Variant; const name: AnsiString;
                     args: TPyList; kw: TPyDict): Variant;
var spec: AnsiString; keys: TPyList; i: Integer;
begin
  spec := '';
  if kw.count > 0 then
  begin
    spec := '>';
    keys := kw.keylist;
    for i := 0 to keys.count - 1 do
    begin
      if i > 0 then spec := spec + '|';
      spec := spec + pystr_of(keys.at(i));
      args.append(kw.fetch(keys.at(i)));
    end;
    keys.Free;
  end;
  Result := PyDynMethL(recv, name, spec, args);
end;

function pyfmt_call(const c: Variant): Variant;
var l: TPyList;
begin
  l := TPyList(pyvarobj(c));
  if pyvar_is_strtag(l.at(0)) then Result := pyfmt_end(c)
  else Result := pydyn_methd(l.at(0), 'format', TPyList(pyvarobj(l.at(1))),
                             TPyDict(pyvarobj(l.at(2))));
end;

function pydyn_meth0(const recv: Variant; const name: AnsiString): Variant;
begin
  Result := PyDynMethN(recv, name, '', 0, pynone, pynone, pynone, pynone);
end;

function pydyn_meth1(const recv: Variant; const name: AnsiString;
                     const a0: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, '', 1, a0, pynone, pynone, pynone);
end;

function pydyn_meth2(const recv: Variant; const name: AnsiString;
                     const a0, a1: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, '', 2, a0, a1, pynone, pynone);
end;

function pydyn_meth3(const recv: Variant; const name: AnsiString;
                     const a0, a1, a2: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, '', 3, a0, a1, a2, pynone);
end;

function pydyn_meth4(const recv: Variant; const name: AnsiString;
                     const a0, a1, a2, a3: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, '', 4, a0, a1, a2, a3);
end;

function pydyn_methkw1(const recv: Variant; const name, kwspec: AnsiString;
                       const a0: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, kwspec, 1, a0, pynone, pynone, pynone);
end;

function pydyn_methkw2(const recv: Variant; const name, kwspec: AnsiString;
                       const a0, a1: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, kwspec, 2, a0, a1, pynone, pynone);
end;

function pydyn_methkw3(const recv: Variant; const name, kwspec: AnsiString;
                       const a0, a1, a2: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, kwspec, 3, a0, a1, a2, pynone);
end;

function pydyn_methkw4(const recv: Variant; const name, kwspec: AnsiString;
                       const a0, a1, a2, a3: Variant): Variant;
begin
  Result := PyDynMethN(recv, name, kwspec, 4, a0, a1, a2, a3);
end;

function pyvar_of_callable(p: Pointer): Variant;
{ A lambda's value is a heap OBJECT pointer, and a pointer-typed local never
  reaches the dynamic-call path (that path keys on tyVariant). Box it, tagging a
  pyeval closure as VT_PYCLOSURE so the existing tag-9 consumers keep working,
  and a lifted bound-fn as VT_BOUNDFN.

  The bound-fn arm used to stamp VType 0 and "ride as a bare payload". That was
  survivable for DISPATCH — every consumer tells the shapes apart by the
  object's magic (pyclosure_is / pyboundfn_is / PyCallableObj), never by the tag
  — but VType 0 is VT_EMPTY, which matches nothing in EmitVariantClear /
  EmitVariantRetain, so the slot holding an escaping closure was not a managed
  slot and the object was never released. Every escaping closure leaked itself
  and everything it had retained
  (bug-nilpy-bound-fn-closure-objects-are-never-freed). }
begin
  PPyRec(@Result)^.Payload := Int64(NativeInt(p));
  if pyclosure_is(p) then PPyRec(@Result)^.VType := VT_PYCLOSURE
  else if pyboundfn_is(p) then PPyRec(@Result)^.VType := VT_BOUNDFN
  { anything else here is a plain compiled code address. It used to ride as
    VT_EMPTY ("a bare payload"), which is what a None binding also wears — so
    the guard's payload test was the only thing separating the two. VT_CALLABLE
    says what it is; the payload is still static, so nothing manages it. }
  else PPyRec(@Result)^.VType := VT_CALLABLE;
end;

{ Reverse bridge, 1-arg form: NilPy's PyMakeDynCall calls this when the callee
  VARIANT is a VT_PYCLOSURE. The var-out call into Result sidesteps the
  Variant-fn-return NRVO corruption. }
function PyClosureCall1(const clv: Variant; const a0: Variant): Variant;
var args: TPyList;
begin
  args := TPyList.Create;
  args.append(a0);
  PyCallClosureBody(PClosureObj(NativeInt(PPyRec(@clv)^.Payload))^.Cidx, args, Result);
  args.Free;
end;

{ Is `p` a closure object rather than a real compiled function address? The
  call-through-field site (`word.native(vm2)`) uses this to choose the bridge.
  Reading the first word of a code pointer is safe; a real function's opening
  bytes will not equal the sentinel address. }
function pyclosure_is(p: Pointer): Boolean;
begin
  pyclosure_is := (p <> nil) and (PClosureObj(p)^.Magic = @PyClosureMagicMarker);
end;

{ Reverse bridge, POINTER form: `word.native(vm2)` where the Callable field holds
  a closure object (uforth's VARIABLE/CONSTANT words). The closure's result is
  discarded — a Forth native word is `-> None`. }
function pyclosure_call1(objptr: Pointer; const a0: Variant): Variant;
var args: TPyList;
begin
  args := TPyList.Create;
  args.append(a0);
  PyCallClosureBody(PClosureObj(objptr)^.Cidx, args, Result);
  args.Free;
end;

type
  { Local to this dispatcher: a callable value reaching `key: Pointer` has
    already lost its Variant wrapper (and with it, for a bound-method-shaped
    value, the VType=8 tag that would normally answer pycallback_is) -- these
    match pylib.pas's own private TPyCbF1/TPyCbM1, redeclared here since that
    pair lives in pylib's implementation section, not its interface. }
  TPyKeyCbF1 = function(const a0: Variant): Variant;
  TPyKeyCbM1 = function(recv: Pointer; const a0: Variant): Variant;
  { matches pylib.pas's own private TPyBoundRec -- the {code,recv} pair
    pybound_new allocates; also private to that unit's implementation. }
  TPyKeyBoundRec = record Code, Recv: Pointer; end;
  PPyKeyBoundRec = ^TPyKeyBoundRec;

{ Call an arbitrary callable VALUE reaching a Pointer-typed parameter (a
  `key=`/`cmp=`-style callback argument) with one Variant argument, keeping
  the result -- unlike pyclosure_call_ptr/pyboundfn_call_ptr, which exist for
  the discard-the-result (event-handler) callers and answer 0. Covers all
  four shapes a NilPy callable value can take:
    - a bound method / a builtin or plain def used as a bare value
      (`f = len`, `f = obj.method`) -- pybound_new's {code,recv} pair,
      identified on the bare pointer via PXXObjIsBoundPair (the Variant-level
      VType=8 tag that pycallback_is normally reads is not available here);
    - a pyeval closure (an interpreted lambda/nested-def) -- pyclosure_is;
    - a lifted bound-fn (a compiled lambda/nested-def with captures) --
      pyboundfn_is;
    - a plain compiled def's bare code address (the one shape with no tag at
      all, identified purely by elimination of the other three).
  feature-nilpy-callable-value-unified-dispatch }
function PyCallKey1(key: Pointer; const a0: Variant): Variant;
var code, recv: Pointer; m1: TPyKeyCbM1; f1: TPyKeyCbF1; res, cref: Variant; kargs: TPyList;
begin
  Result := pynone;
  if key = nil then Exit;
  { a CLASS as the callable constructs (pyvar_callable_ptr's tagged block) }
  if pyclasscall_rtti(key) <> nil then
  begin
    PPyRec(@cref)^.VType := 11;
    PPyRec(@cref)^.Payload := Int64(NativeInt(pyclasscall_rtti(key)));
    res := pynone;
    if NativeUInt(PPyRec(@cref)^.Payload) < 4096 then
    begin
      PPyRec(@cref)^.VType := 13;       { a builtin type's code }
      pybtype_call1(cref, a0, res);
      Result := res;
      Exit;
    end;
    PyClassRefNew(cref, 1, a0, pynone, pynone, pynone, res);
    Result := res;
    Exit;
  end;
  if PXXObjIsBoundPair(key) then
  begin
    { pylib's dispatcher, not a second copy of it: it reads the pair's
      SIGNATURE and fills the parameters this one-argument call omits, so
      `map(q, xs)` over `def q(a, b=1, c=2)` matches `q(x)` written directly.
      This arm used to call through a one-parameter pointer regardless of the
      callee's real arity, which left b and c reading whatever the previous
      call had put there. feature-n-a-callable-value-carries-its-signature-type }
    Result := pybound_pair_call(key, 1, a0, pynone, pynone, pynone,
                                pynone, pynone, pynone, pynone);
    Exit;
  end;
  if pyclosure_is(key) then begin Result := pyclosure_call1(key, a0); Exit; end;
  { `map(s.upper, xs)`, `sorted(xs, key=d.get)`: a builtin's method value }
  if pybuiltinmeth_is(key) then
  begin
    kargs := TPyList.Create;
    try
      kargs.append(a0);
      res := pynone;
      PyBuiltinMethodCallL(key, kargs, res);
    finally
      kargs.Free;
    end;
    Result := res;
    Exit;
  end;
  if pyboundfn_is(key) then
  begin
    res := pynone;
    pyboundfn_callv(key, a0, res);
    Result := res;
    Exit;
  end;
  { an instance with a __call__, out of a variable (written at the call it
    arrives as a bound pair) }
  if PXXObjIsInstance(key) then
  begin
    res := pynone;
    cref := TObject(key);
    if not PyCallDunder(cref, 1, a0, pynone, pynone, res) then
    begin
      res := cref;
      raise TypeError.Create('''' + pytype_name_v(res) + ''' object is not callable');
    end;
    Result := res;
    Exit;
  end;
  { shape D: a bare compiled def's code address, no tag to check }
  f1 := TPyKeyCbF1(key);
  Result := f1(a0);
end;

{ The key calls below go through PyIterCallHook, not PyCallKey1 by name:
  initialization installs it unconditionally, and DCE (DceCondRoots) re-aims
  that install at PyCallKey1Lite when no routine that makes a callable value
  is live. A direct call here rooted the whole dispatch (~314 KB riscv32) in
  any program that sorts or takes a min/max, key or no key.
  feature-nilpy-esp-code-size-blocks-dual-slot-ota }
function min(l: TPyList; key: Pointer): Variant; overload;
var i: Integer; bestK, k: Variant;
begin
  if (l = nil) or (l.count = 0) then
    raise ValueError.Create('min() iterable argument is empty');
  Result := l.at(0);
  if key = nil then bestK := Result else bestK := PyIterCallHook(key, Result);
  for i := 1 to l.count - 1 do
  begin
    if key = nil then k := l.at(i) else k := PyIterCallHook(key, l.at(i));
    if pyvar_lt(k, bestK) then
    begin
      bestK := k;
      Result := l.at(i);
    end;
  end;
end;

function max(l: TPyList; key: Pointer): Variant; overload;
var i: Integer; bestK, k: Variant;
begin
  if (l = nil) or (l.count = 0) then
    raise ValueError.Create('max() iterable argument is empty');
  Result := l.at(0);
  if key = nil then bestK := Result else bestK := PyIterCallHook(key, Result);
  for i := 1 to l.count - 1 do
  begin
    if key = nil then k := l.at(i) else k := PyIterCallHook(key, l.at(i));
    if pyvar_gt(k, bestK) then
    begin
      bestK := k;
      Result := l.at(i);
    end;
  end;
end;

{ A dict yields its KEYS, as it does for `for`, list() and sorted() — the same
  normalisation bug-nilpy-max-and-min-do-not-iterate-a-dict established for the
  plain arms. Delegating to the TPyList routine rather than re-walking keeps the
  empty-sequence ValueError and the first-wins tie rule in ONE place. }
function min(d: TPyDict; key: Pointer): Variant; overload;
var kl: TPyList;
begin
  if d = nil then raise ValueError.Create('min() iterable argument is empty');
  kl := d.keylist;   { fresh, only read -- passed straight through it leaked }
  try
    Result := min(kl, key);
  finally
    PXXObjRelease(Pointer(kl));
  end;
end;

function max(d: TPyDict; key: Pointer): Variant; overload;
var kl: TPyList;
begin
  if d = nil then raise ValueError.Create('max() iterable argument is empty');
  kl := d.keylist;   { fresh, only read -- passed straight through it leaked }
  try
    Result := max(kl, key);
  finally
    PXXObjRelease(Pointer(kl));
  end;
end;

{ pystr_charlist, not a private byte walk: it is the one exploder, so a
  non-ASCII string cannot answer per-byte here and per-character in sorted(). }
function min(const s: AnsiString; key: Pointer): Variant; overload;
var cl: TPyList;
begin
  cl := pystr_charlist(s);   { fresh, only read }
  try
    Result := min(cl, key);
  finally
    PXXObjRelease(Pointer(cl));
  end;
end;

function max(const s: AnsiString; key: Pointer): Variant; overload;
var cl: TPyList;
begin
  cl := pystr_charlist(s);   { fresh, only read }
  try
    Result := max(cl, key);
  finally
    PXXObjRelease(Pointer(cl));
  end;
end;

{ Dispatch on the runtime tag through pylib's ONE object->sequence chain
  (pyseq_of_obj), exactly as sorted(const v: Variant) does, so a user __iter__,
  a tuple and a generator reach min/max by the route that already serves sorted
  and a dict still yields its KEYS. }
function min(const v: Variant; key: Pointer): Variant; overload;
var o: TObject; seq: TPyList;
begin
  if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    seq := pyseq_of_obj(o);
    { seq is a fresh copy (pyseq_of_obj, see pyset_of): release it, or every
      min/max/sorted over a VARIANT leaks one full copy per call }
    if seq <> nil then
    begin
      try
        Result := min(seq, key);
      finally
        PXXObjRelease(Pointer(seq));
      end;
      Exit;
    end;
  end;
  if pyvartag(v) = 6 then begin Result := min(pystr_of(v), key); Exit; end;
  seq := PyEnumMembersOf(v);
  if seq <> nil then
  begin
    try
      Result := min(seq, key);
    finally
      PXXObjRelease(Pointer(seq));
    end;
    Exit;
  end;
  raise TypeError.Create('''' + pytype_name_v(v) + ''' object is not iterable');
end;

function max(const v: Variant; key: Pointer): Variant; overload;
var o: TObject; seq: TPyList;
begin
  if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    seq := pyseq_of_obj(o);
    if seq <> nil then
    begin
      try
        Result := max(seq, key);
      finally
        PXXObjRelease(Pointer(seq));
      end;
      Exit;
    end;
  end;
  if pyvartag(v) = 6 then begin Result := max(pystr_of(v), key); Exit; end;
  seq := PyEnumMembersOf(v);
  if seq <> nil then
  begin
    try
      Result := max(seq, key);
    finally
      PXXObjRelease(Pointer(seq));
    end;
    Exit;
  end;
  raise TypeError.Create('''' + pytype_name_v(v) + ''' object is not iterable');
end;

function min(f: TPyFile; key: Pointer): Variant; overload;
var x: Variant;
begin
  PyObjAsVar(f, x);
  Result := min(x, key);
end;

function min(q: TPyDeque; key: Pointer): Variant; overload;
var x: Variant;
begin
  PyObjAsVar(q, x);
  Result := min(x, key);
end;

function max(f: TPyFile; key: Pointer): Variant; overload;
var x: Variant;
begin
  PyObjAsVar(f, x);
  Result := max(x, key);
end;

function max(q: TPyDeque; key: Pointer): Variant; overload;
var x: Variant;
begin
  PyObjAsVar(q, x);
  Result := max(x, key);
end;


function sorted(d: TPyDict; key: Pointer; reverse: Boolean): TPyList; overload;
var kl: TPyList;
begin
  if d = nil then begin Result := TPyList.Create; Exit; end;
  { keylist CONSTRUCTS a fresh list; sorted(TPyList) copies out of it and
    returns a NEW list, so this snapshot is a pure temporary and a Pascal local
    does not participate in refcounting. Measured 2026-09-14: 584 bytes leaked
    per sorted(dict) call on a 32-entry dict, CPython 0. }
  kl := d.keylist;
  Result := sorted(kl, key, reverse);
  PXXObjRelease(Pointer(kl));
end;

{ `sorted("cba")` -> ['a','b','c']. Python sorts any ITERABLE, and a str is one.
  Without this overload the AnsiString handle bound to the TPyList overload and
  was dereferenced as an object: `sorted(s)` printed an empty list for a short
  string and SEGFAULTED in a larger program
  (bug-nilpy-sorted-over-a-string-segfaults). Same shape as list(const s), which
  already had its own overload — this is the sibling that was missing. }
function sorted(const s: AnsiString; key: Pointer; reverse: Boolean): TPyList; overload;
var cl: TPyList;
begin
  { pystr_charlist, not a private byte walk: `sorted("béa")` split the é into
    its two UTF-8 bytes and answered four elements where list() answered three.
    Same lesson as the note on pystr_charlist — one exploder, not two.
    bug-nilpy-non-ascii-string-surface-measured }
  { the char list is fresh and sorted() copies out of it }
  cl := pystr_charlist(s);
  Result := sorted(cl, key, reverse);
  PXXObjRelease(Pointer(cl));
end;

function sorted(const v: Variant; key: Pointer; reverse: Boolean): TPyList; overload;
var o: TObject; seq: TPyList;
begin
  { dispatch on the runtime tag through pylib's ONE object->sequence chain
    (pyseq_of_obj), exactly as list(const v: Variant) does. This was a
    hand-copied chain of four `is` tests and, like the other copies, it never
    grew the user-`__iter__` arm: `sorted(bag)` answered [] on an object that
    iterates correctly in a `for`
    (bug-nilpy-builtins-over-a-user-iterable-answer-empty). Sorting a dict
    still sorts its KEYS — pyseq_of_obj answers the key list. }
  if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    seq := pyseq_of_obj(o);
    if seq <> nil then
    begin
      try
        Result := sorted(seq, key, reverse);
      finally
        PXXObjRelease(Pointer(seq));
      end;
      Exit;
    end;
  end;
  if pyvartag(v) = 6 then begin Result := sorted(pystr_of(v), key, reverse); Exit; end;
  seq := PyEnumMembersOf(v);
  if seq <> nil then
  begin
    try
      Result := sorted(seq, key, reverse);
    finally
      PXXObjRelease(Pointer(seq));
    end;
    Exit;
  end;
  raise TypeError.Create('''' + pytype_name_v(v) + ''' object is not iterable');
end;

function sorted(l: TPyList; key: Pointer; reverse: Boolean): TPyList;
var r, keys: TPyList; i, n: Integer; ev: Variant; idx: Pointer; {$ifdef PXX_THREADSAFE} own: TPyList; {$endif}
begin
  if l = nil then PyNilIter('iterable');
  {$ifdef PXX_THREADSAFE}
  { in one step: another thread may make it shorter }
  own := nil;
  if PyThreadsOn then begin own := l.copy; l := own; end;
  {$endif}
  r := TPyList.Create;
  Result := r;
  if l = nil then Exit;
  keys := nil;
  idx := nil;
  try
    try
     n := l.count;
     GetMem(idx, n * 4 + 4);
     if (key <> nil) or not PySortOrderFast(l, reverse, idx, n) then
     begin
      keys := TPyList.Create;
      for i := 0 to n - 1 do
      begin
        ev := l.at(i);
        if key <> nil then keys.append(PyIterCallHook(key, ev))
        else keys.append(ev);
      end;
      { a stable merge order over the keys (PySortOrder), each key computed once }
      PySortOrder(keys, reverse, idx, n);
     end;
      for i := 0 to n - 1 do
        r.append(l.at(PInteger(NativeInt(idx) + i * 4)^));
    except
      { A key or __lt__ that raises never hands `r` to the caller, so nobody
        else can free it: one list leaked per failed sorted() call (measured,
        300 -> 600 raising calls: live 301 -> 625). }
      r.Free;
      raise;
    end;
  finally
    if idx <> nil then FreeMem(idx);
    if keys <> nil then keys.Free;
    {$ifdef PXX_THREADSAFE} if own <> nil then PXXObjRelease(Pointer(own)); {$endif}
  end;
end;

{ `map(f, xs)` over an arbitrary callable VALUE -- the general form beside
  the existing map(int|str|float, xs) conversion shims. Same PyCallKey1
  dispatch sorted()'s key= already uses, so every callable shape (a lifted
  lambda, a plain def, a bound method, and a builtin via
  PyGetOrMakeCallableWrapper) works here for free.
  feature-nilpy-aggregate-builtins }
function pymap_call(key: Pointer; l: TPyList): TPyList;
var i: Integer;
begin
  Result := TPyList.Create;
  if (l = nil) or (key = nil) then Exit;
  for i := 0 to l.count - 1 do
    Result.append(PyIterCallHook(key, l.at(i)));
end;

{ `filter(f, xs)` -- keep the elements where f(x) is truthy. `filter(None,
  xs)` (Python's own "keep the truthy elements" shorthand) is key=nil here. }
function pyfilter_call(key: Pointer; l: TPyList): TPyList;
var i: Integer; ev: Variant;
begin
  Result := TPyList.Create;
  if l = nil then Exit;
  for i := 0 to l.count - 1 do
  begin
    ev := l.at(i);
    if key = nil then
    begin
      if pyvar_to_bool(ev) then Result.append(ev);
    end
    else if pyvar_to_bool(PyIterCallHook(key, ev)) then Result.append(ev);
  end;
end;

function pymap_iter(key: Pointer; const v: Variant): TPyIter;
begin
  Result := pyiter_map(key, v);
end;

function pyfilter_iter(key: Pointer; const v: Variant): TPyIter;
begin
  Result := pyiter_filter(key, v);
end;

{ One zipped tuple spread into a call of the callable VALUE cb -- the same
  pyvar_callv<n> an ordinary `c(x, y)` on a variant callee reaches, so a def,
  a lambda, a bound method and a builtin (`map(max, a, b)`) all dispatch as
  they would when called directly. Eight is that family's ceiling. }
function PyCallStarV(const cb: Variant; tp: Pointer): Variant;
var n: Integer; t: TPyList;
begin
  t := TPyList(tp);
  n := 0;
  if t <> nil then n := t.count;
  case n of
    1: Result := pyvar_callv1(cb, t.at(0));
    2: Result := pyvar_callv2(cb, t.at(0), t.at(1));
    3: Result := pyvar_callv3(cb, t.at(0), t.at(1), t.at(2));
    4: Result := pyvar_callv4(cb, t.at(0), t.at(1), t.at(2), t.at(3));
    5: Result := pyvar_callv5(cb, t.at(0), t.at(1), t.at(2), t.at(3), t.at(4));
    6: Result := pyvar_callv6(cb, t.at(0), t.at(1), t.at(2), t.at(3), t.at(4), t.at(5));
    7: Result := pyvar_callv7(cb, t.at(0), t.at(1), t.at(2), t.at(3), t.at(4), t.at(5), t.at(6));
    8: Result := pyvar_callv8(cb, t.at(0), t.at(1), t.at(2), t.at(3), t.at(4), t.at(5), t.at(6), t.at(7));
  else
    raise TypeError.Create('map() over more than eight iterables is not supported');
  end;
end;

function pymap_star_iter(const cb: Variant; items: TPyList): TPyIter;
begin
  PyIterStarHook := @PyCallStarV;
  Result := pyiter_map_star(cb, items);
end;

function pymap_iter_i(key: Pointer; up: TPyIter): TPyIter;
begin
  Result := pyiter_map_i(key, up);
end;

function pyfilter_iter_i(key: Pointer; up: TPyIter): TPyIter;
begin
  Result := pyiter_filter_i(key, up);
end;

{ The drained or listed temporary is only READ -- sorted() builds its own
  list, min()/max() hand back an element -- so each releases it. They did not,
  and `max(map(f, xs))`, `sorted(iter(xs))`, `min(range(n))` leaked the whole
  temporary list per call (pin v451: 2 blocks each). The cursor belongs to the
  caller. Same fault and fix as pylib's sum/tuple/any/all over a cursor. }
function sorted(it: TPyIter; key: Pointer; reverse: Boolean): TPyList; overload;
var tmp: TPyList;
begin
  tmp := pyiter_drain(it);
  Result := sorted(tmp, key, reverse);
  PXXObjRelease(Pointer(tmp));
end;

function min(it: TPyIter; key: Pointer): Variant; overload;
var tmp: TPyList;
begin
  tmp := pyiter_drain(it);
  Result := min(tmp, key);
  PXXObjRelease(Pointer(tmp));
end;

function max(it: TPyIter; key: Pointer): Variant; overload;
var tmp: TPyList;
begin
  tmp := pyiter_drain(it);
  Result := max(tmp, key);
  PXXObjRelease(Pointer(tmp));
end;

function sorted(r: TPyRange; key: Pointer; reverse: Boolean): TPyList; overload;
var tmp: TPyList;
begin
  tmp := list(r);
  Result := sorted(tmp, key, reverse);
  PXXObjRelease(Pointer(tmp));
end;

function min(r: TPyRange; key: Pointer): Variant; overload;
var tmp: TPyList;
begin
  tmp := list(r);
  Result := min(tmp, key);
  PXXObjRelease(Pointer(tmp));
end;

function max(r: TPyRange; key: Pointer): Variant; overload;
var tmp: TPyList;
begin
  tmp := list(r);
  Result := max(tmp, key);
  PXXObjRelease(Pointer(tmp));
end;

function pyclosure_call_ptr(objptr: Pointer; const a0: Variant): Integer;
var args: TPyList; r: Variant;
begin
  args := TPyList.Create;
  args.append(a0);
  PyCallClosureBody(PClosureObj(objptr)^.Cidx, args, r);
  args.Free;
  pyclosure_call_ptr := 0;
end;

{ Trampoline that runs the pending `__body__` def. exec() stores a variant
  pointing here into the caller's namespace dict; NilPy's `ns["__body__"]()`
  unboxes the payload (this address) and calls it with the all-Variant dynamic
  ABI (0 args, Variant result — see PyMakeDynCall / PyDynCallSig). Runs the def
  registered by the immediately-preceding EvalPyStmts over the still-live token
  stream + EnvG. A var-out call into Result (not `Result := CallUserFn(...)`)
  sidesteps the Variant-fn-return NRVO corruption. }
function PyBodyTramp: Variant;
var idx: Integer; noArgs: TPyList;
begin
  idx := FnFind('__body__');
  if idx < 0 then begin PPyRec(@Result)^.VType := 0; PPyRec(@Result)^.Payload := 0; Exit; end;
  noArgs := TPyList.Create;
  CallUserFn(idx, noArgs, Result);
  noArgs.Free;
end;

{ ---- tokenization cache ------------------------------------------------
  A PYTHON-bodied Forth word re-enters EvalPyStmts with the SAME source on
  every execution, and tokenize+preprocess dominated the interpreter (~3ms per
  word — the blocktest ELF-HASH loops made it visible). Direct-mapped cache
  keyed by the raw source; a hit reuses the token arrays by reference. On a
  miss the live refs are NILLED first so Tokenize allocates fresh arrays and
  never mutates a cached buffer in place. }
{$ifdef PXX_ESP_TARGET}
const PYTOK_CACHE = 16;     { ESP: 384 B, not 1.5 KB of SRAM. feature-a-esp-sizes-the-nilpy-lookup-caches-for-sram }
{$else}
const PYTOK_CACHE = 64;
{$endif}
type
  TTokCacheEntry = record
    Src:    AnsiString;
    Kinds:  array of Integer;
    Texts:  array of AnsiString;
    Ints:   array of Int64;
    Floats: array of Double;
    NTok:   Integer;
  end;
var
  TokCache: array[0..PYTOK_CACHE-1] of TTokCacheEntry;

function PyTokCacheSlot(const src: AnsiString): Integer;
var n: Integer;
begin
  n := Length(src);
  if n = 0 then begin PyTokCacheSlot := 0; Exit; end;
  PyTokCacheSlot := (n * 31 + Ord(src[1]) * 7 + Ord(src[n])) mod PYTOK_CACHE;
end;

procedure EvalPyStmts(const src: AnsiString; g: TPyDict; l: TPyDict);
var cslot, si: Integer;
    bodyIdx, LclHold: Integer; fnv: Variant;
begin
  EnvG := g;
  if g <> nil then EnvHoldG := TObject(g) else EnvHoldG := 0;
  if l <> nil then EnvHoldL := TObject(l) else EnvHoldL := 0;
  { Locals live in pyeval's own arrays (see LclSet), and `l` is SEEDED FROM and
    FLUSHED BACK TO them — which is what makes exec bind anything at all.

    It used to be accepted for API compatibility and otherwise ignored, on the
    reasoning that uforth's block locals are function-internal and never read
    back by the host. True of uforth, and false of `exec` as a Python builtin:

      d = {}; exec("x = 1 + 2", d, d); print(sorted(d.keys()))

    left `d` EMPTY where CPython has `['__builtins__', 'x']`. The call compiled,
    ran, returned, and bound nothing — a program depending on it ran to
    completion producing wrong results, which is the failure mode the
    upward-compatibility rule exists to prevent.

    The flush is frame-correct without doing anything about frames: CallUserFn
    saves and restores the whole local frame around a call, so by the time
    control returns here LclN holds exactly the TOP-LEVEL bindings — which is
    precisely the set CPython puts in `l`. A function body's locals were never
    in this frame to leak.
    bug-n-exec-builtin-is-a-silent-no-op-and-eval-is-absent }
  LclN := 0;
  EnvL := l;
  FnN := 0;
  Executing := True;
  BreakFlag := False;
  ReturnFlag := False;
  { Dedent first (as CPython's exec path does via textwrap.dedent): a corpus
    block extracted from indented .UFO source carries a uniform leading indent on
    every line, which would otherwise tokenize as a spurious opening INDENT. }
  cslot := PyTokCacheSlot(src);
  if TokCache[cslot].Src = src then
  begin
    TkKind := TokCache[cslot].Kinds;
    TkText := TokCache[cslot].Texts;
    TkInt := TokCache[cslot].Ints;
    TkFloat := TokCache[cslot].Floats;
    TkN := TokCache[cslot].NTok;
  end
  else
  begin
    TkKind := nil; TkText := nil; TkInt := nil; TkFloat := nil;
    Tokenize(PreprocessFStrings(pytextwrap_dedent(src)));
    TokCache[cslot].Src := src;
    TokCache[cslot].Kinds := TkKind;
    TokCache[cslot].Texts := TkText;
    TokCache[cslot].Ints := TkInt;
    TokCache[cslot].Floats := TkFloat;
    TokCache[cslot].NTok := TkN;
  end;
  Cur := 0;
  SkipSeparators;
  while (CurKind <> PK_EOF) and (CurKind <> PK_DEDENT) do
  begin
    ExecStatement;
    if (not StmtWasCompound) and (CurKind <> PK_EOF) and (CurKind <> PK_DEDENT)
       and not (IsOp(';') or (CurKind = PK_NL)) then
      EvalError('expected end of statement, got "' + CurText + '"');
    SkipSeparators;
  end;
  { The uforth exec() idiom is `exec("def __body__(): ...", env, ns)` followed by
    `ns["__body__"]()`. The loop above only REGISTERED the def (ExecDef records its
    body span). Publish it into the caller's namespace as a callable variant so
    the separate `ns["__body__"]()` reaches it: the value's payload is
    &PyBodyTramp, unboxed and called through the dynamic-call ABI. Keyed with a
    VT_STRING matching NilPy's dict key (PyVarEq compares string content).

    pyvar_of_callable, NOT PyBoxObj: the payload is a CODE ADDRESS, and PyBoxObj
    stamps VT_OBJECT (7), which claims the payload is a headered heap instance.
    Nothing inspected a tag-7 payload as an instance, so the lie was inert —
    until the callee guard began asking whether a tag-7 receiver's class defines
    `__call__`. GetInstanceRTTI then read a class pointer out of the bytes
    BEFORE the trampoline's entry point and PyFindMethCI walked that garbage
    chain, so every uforth run dumped core with its output still unflushed
    (regression-test-uforth-00, bisected to the guard — the guard exposed this,
    it did not introduce it). pyvar_of_callable stamps VT_CALLABLE for a bare
    code address, which is what this is, and takes no phantom reference. }
  if l <> nil then
    for bodyIdx := 0 to FnN - 1 do
      if (FnName[bodyIdx] = '__body__') and (FnParams[bodyIdx] = '') then
        l.store(MakeStr('__body__'), pyvar_of_callable(Pointer(@PyBodyTramp)))
      else
      begin
        { every other def, and a `__body__` with parameters, is a closure over
          the source and exec's globals. It captures no top-level binding: the
          body looks those up when it runs. }
        LclHold := LclN;
        LclN := 0;
        fnv := PyMakeClosure(bodyIdx);
        LclN := LclHold;
        if g <> nil then
          Closures[Integer(PClosureObj(Pointer(PPyRec(@fnv)^.Payload))^.Cidx)].Globals := TObject(g);
        l.store(MakeStr(FnName[bodyIdx]), fnv);
      end;
  { ...and every other top-level binding, which is the general case the
    `__body__` line above was the one hand-wired instance of. }
  if l <> nil then
    for si := 0 to LclN - 1 do
      l.store(MakeStr(LclNames[si]), LclVals[si]);
end;

{ eval(src) — the EXPRESSION twin of the above. Same namespaces, same seeding;
  the difference is that it parses one expression and yields its value instead
  of running a statement sequence.

  A var-out procedure, not a Variant function: a Variant function whose Result
  is assigned from another Variant call corrupts the value under the current
  codegen (see the IMPLEMENTATION NOTE at the top of this unit). Nothing is
  flushed back — an expression binds no names. }
procedure EvalPyExpr(const src: AnsiString; g: TPyDict; l: TPyDict;
                     var res: Variant);
var cslot, si: Integer; tup: TPyList; v: Variant;
begin
  EnvG := g;
  LclN := 0;
  FnN := 0;
  Executing := True;
  BreakFlag := False;
  ReturnFlag := False;
  EnvL := l;
  cslot := PyTokCacheSlot(src);
  if TokCache[cslot].Src = src then
  begin
    TkKind := TokCache[cslot].Kinds;
    TkText := TokCache[cslot].Texts;
    TkInt := TokCache[cslot].Ints;
    TkFloat := TokCache[cslot].Floats;
    TkN := TokCache[cslot].NTok;
  end
  else
  begin
    TkKind := nil; TkText := nil; TkInt := nil; TkFloat := nil;
    Tokenize(PreprocessFStrings(pytextwrap_dedent(src)));
    TokCache[cslot].Src := src;
    TokCache[cslot].Kinds := TkKind;
    TokCache[cslot].Texts := TkText;
    TokCache[cslot].Ints := TkInt;
    TokCache[cslot].Floats := TkFloat;
    TokCache[cslot].NTok := TkN;
  end;
  Cur := 0;
  SkipSeparators;
  ParseExpr(res);
  if IsOp(',') then
  begin
    { a bare tuple: eval("a, b") }
    tup := TPyList.Create;
    pylist_mark_tuple(tup);
    tup.append(res);
    while IsOp(',') do
    begin
      Advance;
      if (CurKind = PK_EOF) or (CurKind = PK_NL) or (CurKind = PK_DEDENT) then Break;
      ParseExpr(v);
      tup.append(v);
    end;
    res := tup;
  end;
  SkipSeparators;
  { CPython's eval takes an EXPRESSION, not a suite: `eval("x = 1")` is a
    SyntaxError there. Refusing trailing tokens keeps that, and keeps the much
    worse silent shape out — half an input evaluated and the rest dropped. }
  if (CurKind <> PK_EOF) and (CurKind <> PK_DEDENT) then
    EvalError('eval() takes a single expression, got "' + CurText + '"');
end;

function pyeval_expr(const src: AnsiString; g: TPyDict; l: TPyDict): Variant;
begin
  EvalPyExpr(src, g, l, Result);
end;

function PyMethCallKwL(obj: Pointer; const name: AnsiString; args, kwNames: Pointer): Variant;
begin
  Result := pynone;
  PyHostCall(obj, name, TPyList(args), TPyList(kwNames), Result);
end;

function PyMethCallL(obj: Pointer; const name: AnsiString; args: Pointer): Variant;
begin
  Result := pynone;
  PyHostCall(obj, name, TPyList(args), TPyList(nil), Result);
end;

initialization
  { The ONE callable dispatcher, published to pylib for the whole run rather
    than only while a map/filter cursor is alive. pylib is the lower unit and
    cannot see PyCallKey1, so anything down there that must CALL a callable
    variant of any of the four shapes (min/max with a `key=` held in a variable)
    goes through this hook — and it was previously installed only by
    pymap_iter/pyfilter_iter, i.e. exactly when a map happened to be running.
    bug-nilpy-min-max-with-a-key-held-in-a-variable-picks-the-numeric-overload }
  PyIterCallHook := @PyCallKey1;
  { ...and the zero-argument call, for a defaultdict's factory }
  PyCall0Hook := @pyvar_callv0;
  PyMethCallHook := @PyMethCallL;
  PyMethCallKwHook := @PyMethCallKwL;

end.
