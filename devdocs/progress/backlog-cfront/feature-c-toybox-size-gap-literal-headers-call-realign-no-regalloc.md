---
slug: feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc
track: C
prio: 55
type: feature
status: backlog
created: 2026-11-15
found-by: size root-cause measurement of toybox 0.8.15 (default build, 3ae36d29f5, --function-sections)
tags: [cfront, codegen, size]
blocked-by: []
summary: "(1) and (2) done (2026-11-22/23), the stack protector failure call 2026-12-01 (-92.8 KB pc kernel), simple call arguments straight into their registers 2026-12-01 (-35.5 KB); open: (3) register allocation. pxx's toybox is 1,688,048 bytes, static with its own libc. gcc's is 475,648 (-Os, dynamic glibc), and 2,037,248 stripped if linked static. On toybox's own code pxx emits ~3.6x gcc: 838 shared functions are 838 KB vs 286 KB, a ratio of about 3.3 at every function size; pxx executes 5.0x the instructions. Gap breakdown: codegen density ~743 KB (61%); runtime in the file ~300 KB (25%, only because glibc is a .so for gcc; weak merging works, no duplicates); C string literals ~190 KB (16%), each carrying a 32-byte AnsiString header plus 16-byte alignment (154 KB of headers over 4,805 literals, 35 KB padding; only 5.5 KB is duplicate text). -O2 changes nothing for C (byte-identical sections). Fixes by cost: (1) emit C literals as plain bytes in .rodata, about -190 KB; (2) drop the per-call stack realignment where the frame depth is already known, 18 B x 8,669 calls, up to -156 KB; (3) register allocation for locals (rbp slot traffic 307 KB + movslq reloads 56 KB), the big one, with cheap peepholes meanwhile (branch on the compare instead of setcc/movzb/cmp, -40..55 KB; add/sub $0, -19 KB). Scripts and data: the session scratchpad tbsize/ (gone after the next wipe)."
---

## Item (1) done 2026-11-22 (claude-pxx): C literals are plain bytes

A C string literal is now its bytes and a NUL in data (InternCStr,
emit.inc). It is deduplicated, unaligned and read-only. Before, it was a
pooled managed-string handle with a 32-byte header and 8-byte alignment.
The C AN_STR_LIT lowering yields IR_CONST_DATA for it, so the `+ 8` past
the length prefix is gone as well. Pascal literals are unchanged.

Two consequences, both fixed in the same change:
- In a `--function-sections` object each literal is its own section,
  `.rodata.pxx.cstrN`, flagged A with alignment 1, like gcc's
  `.rodata.str1.1`. Uncut, the literals rode in whichever data section
  preceded them, and the link GC kept that section alive
  (c_link_gc_dead_undefined_ref went red).
- pxx's hosted `--link` now places `.rodata.*` in a read-only `.rodata`
  after `.text`, as freestanding links already did. It used to merge them
  into `.data`. That merge never showed before, because no `.rodata` input
  had survived the GC in the ld cross-check
  (tools/elf_reader_vs_readelf.sh, which now pins `.rodata` at pxx's
  address too). A C `const` object in a hosted executable is therefore
  read-only now, as with gcc.

Measured with the same sources, before and after:

| program | before | after |
|---|---|---|
| 900-literal test program, data | 61168 | 19802 |
| ...code | 95501 | 91117 |
| Rainyday esp32s3 kernel (text+data) | 1129560 | 1111196 (-18.4 KB) |
| Rainyday pc kernel (text+data) | 1804689 | 1758999 (-45.7 KB) |

Both Rainyday kernels boot in QEMU as before. Toybox was not re-measured.

Test c_string_literal_plain_bytes (gcc-checked on x86-64 and i386, the same
on aarch64, arm32, riscv32 and wasm32) covers indexing, deref, sizeof,
concatenation, embedded NULs, dedup, global tables and returned literals.
Row c_litraw26_sec checks the object layout.

## `add/sub $0` done 2026-11-23 (claude-pxx)

The x86-64 IR_FIELD arm emits nothing for a field at offset 0, and the
imm-fold binop arm emits nothing for `+ 0`, `- 0`, `| 0` and `^ 0`. The
Rainyday pc kernel had 3058 `add $0x0,%rax` and 74 `sub $0x0,%rax`; it
now has none, and its text is 12.8 KB smaller (1716903 -> 1704131). It
boots as before. Rows c_fz026 (the values, against gcc) and c_noaddzero26
(the count). Still open here: (2) the per-call realignment and (3) register
allocation. (2) needs a static rsp depth, and x86-64 codegen does not track
one: pushes come both from the text assembler and from raw EmitB bytes.

## `&&`/`||` on 0/1 operands done 2026-11-23 (claude-pxx)

CMakeTruthy no longer wraps an operand that is already 0/1 (a comparison,
`!`, or an and/or of two such) in `!= 0`. The Rainyday pc kernel had 2242
`setcc; movzx; cmp 0; setne; movzx` doubles. Text, same source:

| kernel | before | after |
|---|---|---|
| pc | 1704131 | 1628910 (-75 KB) |
| esp32s3 | 1108956 | 1044536 (-64 KB, 5.8%) |

Both boot as before. Test c_logical_operand_already_boolean, gcc-checked on
x86-64, i386, aarch64, arm32, riscv32 and wasm32 and at -O2; rows on x86-64
and aarch64.

## Negated short-circuit conditions done 2026-11-23 (claude-pxx)

IRLowerCondJump branches on x and y for `(x && y) == 0` (a C `!(x && y)`,
and every `for` test of an `&&`/`||`, built as `if (cond == 0) break`),
instead of storing the `&&` in a temp. pc text 1628910 -> 1622846
(-6.1 KB), esp32s3 1044536 -> 1041804 (-2.7 KB); both boot. The ~1400
bool store/reload pairs left are value uses (`return a && b;`, `x = a < b`)
and need the register-allocation item. Test c_negated_short_circuit_branch.

## `xor eax, eax` for al = 0 done 2026-11-23 (claude-pxx)

Before a C call x86-64 set al (vector registers used, for variadic
callees) with `mov eax, 0`, 5 bytes, before 10935 calls in the Rainyday pc
kernel. `xor eax, eax` is 2; the flags it clobbers are dead before a call.
pc text 1622846 -> 1589910 (-32.9 KB); boots. Test
c_vararg_vector_count_zero, row c_vacnt26.

Correction: row c_noaddzero26 (72d13651f7) counted in an executable, which
objdump cannot disassemble (no section headers), so it printed 0 whatever
the code. It and c_vacnt26 now count in an `--emit-obj` object; both fail
with the compiler from before their fix (545 and 585) and pass now.

## Store->reload for C locals at -O2 done 2026-11-23 (claude-pxx)

IRMarkRedundantReloads (the -O3 pass: a load is dropped only when nothing at
all is emitted between the store and it) now also runs for C at -O2, the
default. In C it never takes a global: pxx drops `volatile`, so a volatile
global (a flag an interrupt handler writes) would look like any other.
Globals were 244 bytes of the gain anyway. pc text 1589910 -> 1581379
(-8.5 KB); boots. Far less than the ~6800 same-slot pairs suggest: most of
them are inside one statement or across a construct the pass does not
see through, which is the register-allocation item again.

Also found and fixed while measuring -O3 (which is larger than -O2 for the
kernel, 1626396): bug-freestanding-o3-trips-the-no-sse-refusal.

Correction, same day: fc7bbfef34 still skipped the reload of a VOLATILE
LOCAL (`volatile int x = 3; x = 4; return x + x;` read x from rax once),
which gcc never does. The C lexer drops `volatile` before it is a token,
so it now marks the token after the word (CAttrFlags $8000), and
ParseCSubroutine keeps every reload in a definition holding one
(CBodyMentionsVolatile). Cost: 289 bytes of pc text. Test
c_volatile_local_reloaded, row c_volrl26_marks. A typedef'd volatile scalar
local is still not seen; recording volatile on symbols would close that.

## (2) The per-call realignment done 2026-11-23 (claude-pxx)

Every C call was wrapped in `mov r11, rsp; and rsp, -16; push r11` and
`sub rsp, 8` (when the stack arguments were even), with `mov rsp, [rsp+8]`
after it: 18 bytes. The Rainyday pc kernel had 14,941 of these, ~269 KB.

The x86-64 code generator now knows rsp in a C body:
- The body aligns rsp once, right after the prologue: `and rsp, -16` (only
  a C body that makes a call and has no alloca, and not for Windows).
  `leave` restores rsp from rbp, so the epilogue is unaffected.
- Every IR statement row starts at that base, depth 0.
- EmitAsmX64 counts each push, pop and `sub/add rsp, N` it assembles
  (X64DepthScan, asmtext.inc). The x86-64 raw-byte ones call X64DepthAdd.
  Any other write to rsp makes the depth unknown, and that call realigns
  the old way. After the old sequence the count is restored, because the
  sequence puts rsp back exactly.
- A call pads with one `push rax` when the depth plus its stack arguments is
  8 mod 16, and afterwards drops pad and arguments with `add rsp, N` (or
  `pop r11` for 8). The drop is computed from the call alone, so a miscount
  could misalign a call but never lose rsp. The compiler also refuses to
  emit a call whose count is not 0 mod 16 at the call instruction.
- An indirect call reads its callee from `[rsp + args + pad]`. Nothing is
  read back from the stack after any call, so a returns-twice callee
  (setjmp through a pointer, why IRCallRspSlot exists) is fine on this path.

Proof of the count: PXXDBG=x.rspcheck puts `test spl, 15; jz; ud2` before
every call that skipped its realignment. The Rainyday pc kernel built that
way (10,957 checks) boots and passes `test` and `test-sh`, and the C
conformance suite passes 220/220 with it. PXXDBG=x.realign turns the whole
thing off; PXXDBG=x.depth prints each place the count gives up.

| pc kernel text | bytes |
|---|---|
| before (PXXDBG=x.realign) | 1,584,884 |
| after | 1,396,804 (-188 KB, -11.9%) |

Test c_call_alignment_without_per_call_realign: each callee checks a local
declared aligned(16), reached from nested calls in arguments, stack
arguments, an __int128 pad slot, varargs with doubles, indirect calls, ?:
and &&/|| in arguments, a struct by value and a setjmp body. Same output as
gcc at -O0, -O1 and -O3 and under x.rspcheck. Control: a compiler padding
the wrong way (its compile-time refusal disabled) reports 25 misaligned
calls, and under x.rspcheck traps. Row c_callal26_one_realign: main keeps
one `and rsp, -16` (42 before).

Left: the stack-protector failure call in each protected epilogue still
realigns (cold, never returns). Pascal bodies are unchanged. A Pascal body's
statement rows are not known to be balanced (exception frames), so it has
no count.

Found on the way, not changed: `__builtin_frame_address(0)` is the address
of a hidden local, not rbp (by design, cparser.inc), so it cannot probe
alignment.

Still open here: (3) register allocation for locals.

## The stack protector's failure call done 2026-12-01 (claude-pxx)

The leftover from (2): every protected epilogue still wrapped its
`call __stack_chk_fail` in the old realignment, `mov r11, rsp; and rsp,
-16; sub rsp, 8; push r11; xor eax, eax` before and `pop r11; mov rsp,
r11` after, 26 bytes after the `je` on 4,643 functions of the Rainyday pc
kernel (the largest single repeated sequence in it).
X64EmitEpilogNoreturnCall (ir_codegen.inc) now emits the call the way gcc
does:
- In a body whose depth is counted, a bare `call`. The epilogue is reached
  only between statement rows, so rsp is at the aligned base. That includes
  the fall-through epilogue after the body, which the C parser emits once
  the count has stopped, hence CSspAligned.
- In a body without the count (its only call is this one, or it has an
  alloca), `and rsp, -16; call`. The old rsp is not needed back, because
  __stack_chk_fail never returns.
- There is no `xor eax, eax`: __stack_chk_fail(void) is not variadic.
- An internal __stack_chk_fail (defined in the same unit) and Windows keep
  EmitCallProc's call.

| Rainyday pc kernel (ea96fbf), text | bytes |
|---|---|
| before (pxx 2c42fcaa33) | 1,724,088 |
| after | 1,631,272 (-92.8 KB, -5.4%) |

The kernel passes `test` and `test-sh`, both as built and built with
PXXDBG=x.rspcheck (a `ud2` before every counted call that is misaligned).
Test c_stack_protector_external_fail (+ _handler, in its own object):
overflows of a protected function that makes calls and of a leaf one,
against gcc; also built under x.rspcheck. Row c_sspx26_shape pins the two
shapes. The baseline kernel's disassembly is the control: the wrapper
after every check.

## Simple call arguments straight into their registers done 2026-12-01 (claude-pxx)

The SysV direct-call arm evaluated every register argument into rax, pushed
it, and popped the lot into rdi..r9 (`push rax; pop rdi; pop rsi` alone was
7,193 times in the kernel). An argument that needs no evaluation now skips
the push and the pop, and is loaded into its register after the others are
popped (CArgRegDirect / CArgRegDirectLoad, ir_codegen.inc):
- an integer constant: `xor r32` for 0, `mov r32, imm` up to 2^32-1, `mov
  r64, simm32`, else `movabs`;
- a non-array local or by-value parameter of an ordinal or pointer type, 1
  to 8 bytes, whose address is never taken (ArgSymAddrClean) in a body that
  mentions no volatile: `mov` from its resident register, else
  movsx/movzx/movsxd/`mov r32`/`mov r64` from its slot, as EmitLoadVar
  extends it;
- the address of a plain local: `lea reg, [rbp+off]`.
C bodies only, not Windows. Stack, aggregate and SSE arguments, and the
hidden struct-return pointer (r10, set after), are unchanged.

| Rainyday pc kernel (ea96fbf), text | bytes |
|---|---|
| before (pxx 9e6952ac5c) | 1,631,272 |
| after | 1,595,755 (-35.5 KB, -2.2%) |

The kernel passes `test` and `test-sh`, as built and with x.rspcheck. Test
c_call_args_direct_registers, against gcc and under x.rspcheck: every width
and signedness, constants at each encoding boundary, call-bearing siblings,
eight arguments (two on the stack), variadic printf, a struct returned
through the hidden pointer, an address-taken local. Row c_cargd26_shape
pins the six loads of one call.

Still open here: (3) register allocation for locals.

## Float compare-into-branch, peeled `(cmp) == 0`, do-while branches, `return e` in rax done 2026-12-04 (claude-pxx)

Bucketing the `setcc` left in five Lua objects (lvm, lparser, lcode, lstrlib,
ltable, runtime included) put float compares first: about 700 of the 2,475
were `ucomisd; setcc; setnp/setp; and/or; movzx; test; je`. Four changes,
x86-64, -O1 and up (the return one -O2, C only):

- IR_JUMP_IF_FALSE asks IR_BINOP's float arm (FloatCmpFlagsNode, by node
  identity) to stop at `ucomisd` and branches on the flags: `==` is
  `jne; jp`, `!=` is `jp +6; je`, `<`/`<=` compare right against left so
  every ordered relation is one `jbe`/`jb` (false on unordered). Any other
  arm that lowers the node ignores the request and the branch tests rax.
- JifPeel: `(cmp) == 0` and `(cmp) != 0` around a compare branch on the
  compare itself, jumping when it is TRUE for `== 0`. The AST-level peel in
  IRLowerCondJump could not invert a float compare (NaN); this one never
  inverts, it flips the branch sense. IRStmtFirstEvaluated and
  CalleeScratchAssign peel through the same function.
- AN_REPEAT (C do-while) lowers its condition with IRLowerCondJump like
  AN_WHILE, so `do ... while (a && b)` no longer stores the `&&` in a temp.
- `return e;`: when the store into Result is the statement right before the
  return's IR_TERMINATE and EmitProcEpilog has emitted nothing since
  (CodeLen = RetStoreEnd: no cleanup, no label), the store is cut back off
  and rax re-extended (EmitReExtendRax), or left alone after an in-range
  constant. `mov eax,1; mov [rbp-c],eax; movsxd rax,[rbp-c]` is now
  `mov eax,1`.

Lua objects: setcc 2,475 -> 849; code lvm 408,097 -> 397,405, lcode
349,711 -> 339,438 (about 2.6% each). Rows c_fcmpbr* and c_retrax* check
the output against gcc -O0/clang (floats: gcc -O2 folds `!(a==b)` on a NaN
differently) and gcc -O2, at -O0/-O2/-O3, and count the firings per test
function (PXXDBG=a.fcmpbr / a.retstore).


## The dead fall-through epilogue done 2026-12-04 (claude-pxx)

Every C function whose body ends in `return e;` (or a jump) carried a second,
unreachable epilogue after it: the result reload, the callee-saved restores,
`leave; ret`. IREmitMachineCode now records the CodeLen at which the last
statement that never falls through (IR_TERMINATE, IR_JUMP) ended; when that
is the end of the body and no IR label sits there, ParseCSubroutine skips the
fall-through EmitProcEpilog. -O1 and up, x86-64. 609 bodies in the return
test's binary (runtime included); lvm 399,654 -> 390,591, ltable 323,970 ->
314,930. Row c_deadepi_skips counts 21 skips and checks that vfall (falls
through) keeps its epilogue; test-lua, test-cjson and test-zlib pass.

On (3): -O3 locals residency makes the Lua objects LARGER than -O2 (lvm
399,654 -> 413,561), so promoting it is no size win, and the linear-scan
allocator was declined on 2026-08-31 (feature-opt-o3-register-pressure, with
a revival condition). Taking it up again for SIZE is a new justification
that the owner should rule on; parked until then.


## C integer constant folding done 2026-12-04 (claude-pxx)

Measured before building: luaV_execute is 20,362 pxx instructions against
gcc's 3,508, and frame traffic is only 2,819 of them. The bulk is constant
arithmetic run every time: Lua's GETARG/MASK1 macros, `~((~(Instruction)0)
<< n) << p`, reach codegen as trees of IR_CONST_INT (`xor eax,eax; not rax;
shl rax,7; mov eax,eax ...`). The C front end folds nothing, and the July
const-fold pass was measured on the Pascal self-compile only (see the NOTE
above IROptWarnMissedFoldFire).

IROptConstFoldC (ir.inc, first in IROptimize, C programs, -O1 and up) folds
IR_BINOP + - * & | ^, compares, << >> and IR_NOT / IR_NEG over integer
constants, EXACTLY as the x86-64 emitter would compute them (64-bit ALU, the
shift arms' leading widen and trailing narrow); shifts only for in-range
counts and compares only where 32 and 64 bits agree, so 32-bit backends get
the same low bits. Not folded: / and %, floats, booleans, 128-bit, {$Q+}.

Checked by c_constant_fold_matches_gcc: 1,500 random constant expressions
over every integer width; the folding compiler's output was identical to the
non-folding one on all of them before the expected file was taken from gcc.
The same differential found bug-c-unary-minus-on-unsigned-int-is-not-wrapped
(fixed alongside). Lua objects: lvm 390,591 -> 363,019 (-7.1%), lcode
332,465 -> 325,142, ltable 314,930 -> 311,445.


## AL only for variadic calls; -O2 param residency only in loops (2026-12-04, claude-pxx)

Instruction buckets of the Rainyday pc kernel (pxx 1,442,597 code bytes in
381,757 instructions; gcc 734,261 in 185,336) named two cheap patterns:
`xor eax, eax` before 13,822 calls (AL matters only to a variadic callee),
and a save/load/restore of r14/r15 in thousands of short functions whose
params no loop touches. X64CallNeedsAl and RegcallSymUsedInLoop: pc kernel
text 1,482,153 -> 1,458,913 -> 1,378,004 (gcc 832,289); boots, test PASS.

One epilogue tail per body: a second or later return jumps to the first
return's restores + canary check + `leave; ret` (X64EpiTailPos). pxx had a
full 19-byte stack-protector check at every return, 4,069 checks in 779
protected kernel functions (gcc: 925 in 601). Text 1,378,004 -> 1,311,765.
The 779 vs 601 is NOT a rule difference (2026-12-05, per function, by the
__stack_chk_guard relocation in each .o): of the 282 functions only pxx
protects, 209 do not exist in gcc's objects (inlined into callers, which gcc
then protects instead, or not), 20 are protected in a gcc .part/.isra clone,
and the rest are the shape `uint32_t r[4]; cpuid(n, 0, r); ... r[2] ...`:
gcc inlines the helper, scalar-replaces the array, and nothing is left in
memory to protect. pxx keeps the array addressable, and protecting it is
right. Closing this gap means inlining small static helpers and scalar
replacement, not changing the protector rule.

Biggest remaining bucket: 367 KB of `mov` to/from [rbp] slots, 25% of the
code, which is the register allocator's job. Also seen: `and rsp, -16`
realigns around calls whose frame alignment is known, `push rax; pop rdi`
argument shuffles.

Still open here: (3) register allocation for locals (revived by the owner
2026-12-04, see feature-opt-o3-register-pressure).

C inlining of small static helpers, measured and not built (2026-12-05,
claude-pxx). A `--c-inline` prototype retained every file-scope `static` C
function whose body is one `return expr;` (1,764 in the kernel build) through
the Pascal inliner (shape 1), substituting an argument only when its type is
the parameter's. Correct on a targeted test at -O2/-O3, but kernel text:

    off                          1,281,480
    body cap 1 / 2 / 4 nodes     1,281,480
    body cap 8 nodes             1,281,384
    body cap 48 nodes (default)  1,284,616

A call is 5 bytes; an inlined copy plus argument temps in this accumulator
code costs as much or more. gcc's win from inlining is what it does AFTER
(constant propagation, scalar replacement of the cpuid arrays, dead branches),
none of which pxx does on the spliced body. Same conclusion as the --regalloc
measurement: the lever is the instruction selector, not admitting more.
