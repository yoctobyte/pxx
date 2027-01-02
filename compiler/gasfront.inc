{ SPDX-License-Identifier: MPL-2.0 }
{ ===== GNU as source (.S / .s) -> ELF64 relocatable object =================

  The frontend Gibux's boot.S and entry.S needed to build with pxx alone
  (feature-gas-frontend, item 5 of feature-gibux-kernel-builds-with-pxx).
  `.S` goes through pxx's C preprocessor first, with __ASSEMBLER__ defined;
  `.s` does not. The output is always an ET_REL object (--emit-obj implied):
  an assembler has nothing to link on its own.

  NOT A SECOND ASSEMBLER. Every ordinary instruction is handed to the AT&T
  reader of GNU inline asm (asmatt.inc: AttEncodeOne -> AsmDispatch), the one
  x86-64 encoder. This file adds what a source FILE has and a template does
  not: sections, symbols, data directives, macros, branches to symbols, and
  relocations. Its single trick is the PLACEHOLDER: an operand that names a
  symbol is rewritten to a unique 32-bit constant, encoded, and the constant's
  bytes are then found in the instruction -- that offset is where the
  relocation goes. A placeholder that cannot be found exactly once is an error,
  never a guess (an 8- or 16-bit symbolic operand, say).

  `.code32` reuses the 64-bit encoder too. For every instruction a REX-free
  64-bit encoding exists, the bytes ARE the 32-bit encoding, provided:
    - a 32-bit address register is encoded by its number with no 0x67 prefix
      (AttGasCode32 in asmatt.inc), so `(%edi)` comes out as 32-bit `(%edi)`;
    - an absolute address uses the SIB no-base form (mod=00 rm=100 SIB=25),
      which both modes decode the same; never mod=00 rm=101, which is
      RIP-relative in one and absolute in the other;
    - no REX prefix appears (it is inc/dec in 32-bit mode) -- refused here.
  ljmp/lcall (EA/9A ptr16:32) exist only in 32-bit mode and are encoded here.

  `.code16` rides on `.code32`: the instruction is encoded as 32-bit code and
  GasCode16Fix rewrites the operand size (66), the address size (absolute ->
  disp16, a 32-bit register -> 67) and a few short forms, in gas's byte order.

  Branches (jmp/call/jcc/loop) are encoded here. jmp and jcc relax the way
  gas does: every one starts as rel8 (EB, 7x), and a pass whose resolution
  finds a short one out of range, or not resolvable in its own section, marks
  it long and assembles the text again; branches only grow, so it ends.
  libffi's x86/unix64.S needs it: a 16-byte jump-table entry holds
  `endbr64; movq; jmp` only with the short jmp, and `.org` checks it
  (feature-gas-what-libffi-x86-assembly-needs). call stays rel32, loop/jecxz rel8 and local
  only. A target in the same section is resolved here; anything else becomes
  R_X86_64_PLT32 (call, jmp, jcc) the way current binutils writes it.

  Expressions follow gas's precedence, which is NOT C's: `|` `&` `^` bind
  tighter than `+` `-`. A value is constant + symbol - symbol; a difference of
  two symbols in one section folds to a constant at the end. }

const
  GAS_PH0 = $3C5A7E1D;
  GAS_PH1 = $2B4D6F19;
  GAS_PHR = $1E3D5C7B;   { the rip operand's: encoded absolute, then rewritten }
  GFK_ABS    = 0;   { unsigned/any absolute: data, and .code32 operands }
  GFK_ABS32S = 1;   { a sign-extended imm32/disp32 in 64-bit code }
  GFK_PC     = 2;   { pc-relative disp32 (rip operands) }
  GFK_PLT    = 3;   { a branch's rel32 }
  GFK_PC8    = 4;   { loop/jecxz rel8: local only }
  GFK_GOTPC  = 5;   { sym@GOTPCREL(%rip): the GOT slot, never resolved here }
  GFK_ULEB4  = 6;   { .uleb128 of a symbol difference: four bytes, padded }
  GFK_SLEB4  = 7;   { .sleb128 likewise }
  GFK_GOTPC32 = 9;  { $_GLOBAL_OFFSET_TABLE_ in an i386 immediate: R_386_GOTPC, the
                      field's offset in its instruction in the addend, as gas }
  GFK_GOTOFF = 8;   { sym@GOTOFF(%ebx), i386 only: R_386_GOTOFF, never resolved here.
                      Linux's 32-bit vDSO. feature-nodisx-linux-recipe }
  { aarch64 (--target=aarch64): one per relocation field of a 32-bit word.
    The branch-like ones are resolved here when the target is a local label
    of the same section; ADRP and the :lo12: ones are always relocations.
    feature-aarch64-kernel-mode-codegen }
  GFK_A64_B26    = 20;  { b: R_AARCH64_JUMP26 }
  GFK_A64_CALL26 = 21;  { bl: R_AARCH64_CALL26 }
  GFK_A64_B19    = 22;  { b.cond, cbz, cbnz: R_AARCH64_CONDBR19 }
  GFK_A64_B14    = 23;  { tbz, tbnz: R_AARCH64_TSTBR14 }
  GFK_A64_ADR    = 24;  { adr: R_AARCH64_ADR_PREL_LO21 }
  GFK_A64_LD19   = 25;  { ldr (literal): R_AARCH64_LD_PREL_LO19 }
  GFK_A64_ADRP   = 26;  { adrp: R_AARCH64_ADR_PREL_PG_HI21 }
  GFK_A64_ADDLO  = 27;  { add :lo12: R_AARCH64_ADD_ABS_LO12_NC }
  GFK_A64_LDST8  = 28;  { ldr/str :lo12: by access size, the _NC forms }
  GFK_A64_LDST16 = 29;
  GFK_A64_LDST32 = 30;
  GFK_A64_LDST64 = 31;
  GFK_A64_LDST128 = 32;
  GAS_FIX_CALL = -2; { GasFixBr: a call/rip fixup, relocated against a global }
  GAS_SYM_HASH = 4096;

var
  GasSecName: array of AnsiString;
  GasSecData: array of AnsiString;
  { the bytes a section holds: GasSecData[k] is a buffer that grows by
    doubling, so only its first GasSecLen[k] bytes are the section. A byte
    appended as `s := s + ch` copied the whole section each time, quadratic:
    libbid's bid64_div.s (2 MB of DWARF data) took 564 s and 8.8 GB. }
  GasSecLen: array of Int64;
  GasSecSize: array of Int64;
  GasSecType: array of Integer;      { 1 PROGBITS, 8 NOBITS, 7 NOTE }
  GasSecFlags: array of Integer;     { SHF_WRITE 1, SHF_ALLOC 2, SHF_EXECINSTR 4, SHF_MERGE $10, SHF_STRINGS $20 }
  { sh_entsize, the fourth `.section` argument of an "M" section: Linux's
    `.pushsection .discard.annotate_insn,"M",@progbits,8`. Without the flag
    and the size, ld -r kept gas's (and pxx's C) section apart from
    gasfront's, and objtool read one of the two: "unannotated
    intra-function call" in vmlinux.o. }
  GasSecEntSize: array of Int64;
  GasPendingEntSize: Int64;
  GasSecAlign: array of Integer;
  { gas pads code alignment after a data directive with one 0x90 before its
    nop pattern; this records whether the section's last bytes were data.
    feature-gas-nop-padding-as-gas }
  GasSecTailData: array of Boolean;
  { gas's frags: a relaxable branch, an alignment or an .org starts a new one
    in its section, and a label difference in an INSTRUCTION operand is a
    constant (short form) only when both labels are already defined in the
    same frag; otherwise gas keeps the long form and fixes the value up.
    GRUB cdboot.S `movl %cs: bi_length - L_next(%bx), %ecx` (disp16),
    lnxboot.S `subw $(L_normalize - start), %bx` (imm16).
    feature-gas-a-label-difference-across-a-frag-is-not-a-constant }
  GasSecFrag: array of Integer;
  GasSymFrag: array of Integer;
  GasEvalSizing: Boolean;
  GasInData: Boolean;
  GasSecCount, GasCur, GasPrev: Integer;
  { .pushsection/.popsection: the sections (current, previous, subsection)
    to return to. Linux's headers push for every __ex_table, .altinstructions
    and .discard entry. feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  GasPushCur, GasPushPrev: array of Integer;
  GasPushSub: array of Int64;
  GasPushN: Integer;
  { the label differences read before they were known (GasProvFold), and the
    labels' sections and values at the end of the previous pass }
  GasPvP, GasPvM: array of Integer;
  GasPvV: array of Int64;
  GasPvN: Integer;
  GasOldSec: array of Integer;
  GasOldVal: array of Int64;
  GasOldN: Integer;
  GasCode32: Boolean;
  { --target=i386: write an ELF32 EM_386 object with REL relocations (the
    addend stored in the section bytes, as gas --32 does), and start every
    pass in .code32. feature-gas-i386-objects }
  GasElf32: Boolean;
  { --target=aarch64: an EM_AARCH64 object; instructions go through the
    inline-asm encoder of casm_a64.inc, # starts an immediate (a comment only
    at the start of a line), // is the comment, .align is a power of two and
    .word is four bytes. feature-aarch64-kernel-mode-codegen }
  GasA64: Boolean;
  GasCode16: Boolean;     { .code16: GasCode32 is set too (see GasCode16Fix) }
  GasCode16Gcc: Boolean;  { .code16gcc: 16-bit code whose stack operations are 32-bit (gcc -m16) }

  GasSymName: array of AnsiString;
  GasSymSec: array of Integer;       { -1 undefined, -2 an equate's constant,
                                       -3 a deferred equate: GasSymVal +
                                       GasSymEqP - GasSymEqM, folded at resolve }
  GasSymEqP, GasSymEqM: array of Integer;
  GasSymVal: array of Int64;
  GasSymGlobal, GasSymWeak, GasSymHidden, GasSymUsed: array of Boolean;
  GasSymType: array of Integer;      { 0 notype, 1 object, 2 func }
  { `.comm sym, size, align`: a COMMON symbol (SHN_COMMON, value = its
    alignment, st_size = its size) unless `.local` named it first, which makes
    it a local object in .bss. feature-gas-x87-for-gcc-4-7-4 }
  GasSymComSize, GasSymComAlign: array of Int64;
  { local commons (.lcomm, .local + .comm): placed at the end of .bss once
    the source is read, where gas puts them }
  GasLComSym: array of Integer;
  GasLComCnt, GasLComAl: array of Int64;
  GasLComN: Integer;
  { `.size NAME, EXPR`: the st_size written (Linux's objtool finds a
    function's end by it). feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  GasSymSz: array of Int64;
  { `NAME = SYM` (`.set NAME, SYM`) with no offset: SYM, whose type and
    size NAME takes when it has none of its own, as gas copies them (head_64.S's
    __pi_ aliases are OBJECTs with a size). -1 none. feature-nodisx-linux-recipe }
  GasSymAlias: array of Integer;
  GasExRegs, GasExRegsCmp: Integer;   { registers read in an expression, and those compared }
  { `NAME = %reg` (and `NAME = OTHER` of such a NAME): a register alias,
    put for NAME in an instruction's operands. Linux's sha256-ssse3-asm.S
    `X0 = %xmm4`, rotated with `X_ = X0; X0 = X1; ...`.
    feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  GasAlName, GasAlReg: array of AnsiString;
  GasAlN: Integer;
  GasSymLocalDecl: array of Boolean;
  GasSymNext: array of Integer;
  GasSymOut: array of Integer;
  GasSymCount: Integer;
  GasSymHead: array[0..GAS_SYM_HASH - 1] of Integer;

  GasNumN, GasNumLast, GasNumFwd: array of Integer;
  GasNumCount: Integer;
  GasTmpCount: Integer;

  GasFixSec, GasFixSize, GasFixKind, GasFixP, GasFixM, GasFixLine: array of Integer;
  GasFixPos, GasFixEnd, GasFixC: array of Int64;
  GasFixCount: Integer;
  GasFixBr: array of Integer;      { the relaxable branch a fix is, or -1 }

  { relaxation: branch n of the pass is long when GasBrLong[n] }
  GasBrN: Integer;
  GasBrLong: array of Boolean;
  GasBrGrew: Boolean;

  GasMacName, GasMacParams, GasMacBody: array of AnsiString;
  GasMacCount: Integer;
  GasMacCounter: Integer;
  GasDepth: Integer;

  { block collection: .macro .. .endm and .rept .. .endr }
  GasCollect: Integer;             { 0 none, 1 macro, 2 rept }
  GasCollectNest: Integer;
  GasCollectBody: AnsiString;
  GasCollectIdx: Integer;          { the macro being defined }
  GasReptCount: Int64;
  { .irp/.irpc (GasCollect 3): the body is kept as a one-parameter macro
    (GasCollectIdx), run once per value }
  GasIrpVals: array of AnsiString;
  GasIrpN: Integer;

  GasLineNo: Integer;
  GasFile: AnsiString;

  { the expression cursor }
  GasEx: AnsiString;
  GasExPos: Integer;

  { per-instruction placeholders }
  GasPhC: array[0..1] of Int64;
  GasPhP, GasPhM: array[0..1] of Integer;
  GasPhCount: Integer;
  GasRipC: Int64;
  GasRipP, GasRipM: Integer;
  GasHaveRip: Boolean;
  { sym@PLT / sym@GOTPCREL: what the expression just read asked for (0 none,
    1 PLT, 2 GOTPCREL), and whether its caller may take it -- a branch takes
    @PLT (a branch's reloc is PLT32 anyway), a rip operand @GOTPCREL.
    Anywhere else the suffix is refused rather than dropped.
    feature-gas-x87-for-gcc-4-7-4 }
  GasExReloc: Integer;
  GasExPltOk, GasExGotOk, GasExGotOffOk: Boolean;
  GasRipGot: Boolean;
  GasPhGotOff: array[0..1] of Boolean;   { the displacement was sym@GOTOFF }
  GasPhMem: array[0..1] of Boolean;   { .code16: the placeholder is an absolute address }
  GasPhImm: array[0..1] of Boolean;   { the placeholder is a `$` immediate }
  GasNeed67: Boolean;                 { .code16: a memory operand names a 32-bit register }

  GasOut: array of Byte;
  GasOutLen: Integer;

procedure GasError(const msg: AnsiString);
begin
  ErrorNoPos(GasFile + ':' + AIntToStr(GasLineNo) + ': ' + msg);
end;

{ ---- small text helpers ---- }

function GasIsIdStart(c: Char): Boolean;
begin
  Result := ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) or
            (c = '_') or (c = '.') or (c = '$');
end;

function GasIsIdChar(c: Char): Boolean;
begin
  Result := GasIsIdStart(c) or ((c >= '0') and (c <= '9'));
end;

function GasLowerCh(c: Char): Char;
begin
  if (c >= 'A') and (c <= 'Z') then Result := Chr(Ord(c) + 32) else Result := c;
end;

function GasIsDigit(c: Char): Boolean;
begin
  Result := (c >= '0') and (c <= '9');
end;

function GasTrim(const s: AnsiString): AnsiString;
var a, b: Integer;
begin
  a := 1; b := Length(s);
  while (a <= b) and ((s[a] = ' ') or (s[a] = #9) or (s[a] = #13)) do Inc(a);
  while (b >= a) and ((s[b] = ' ') or (s[b] = #9) or (s[b] = #13)) do Dec(b);
  Result := Copy(s, a, b - a + 1);
end;

function GasLower(const s: AnsiString): AnsiString;
var i: Integer; r: AnsiString;
begin
  r := s;
  for i := 1 to Length(r) do
    if (r[i] >= 'A') and (r[i] <= 'Z') then r[i] := Chr(Ord(r[i]) + 32);
  Result := r;
end;

{ Split at top-level commas: not inside ( ) or a "string". }
function GasSplitCount(const s: AnsiString): Integer; forward;
function GasSplitItem(const s: AnsiString; k: Integer): AnsiString;
var i, depth, n, start: Integer; inStr: Boolean;
begin
  Result := '';
  depth := 0; n := 0; start := 1; inStr := False;
  i := 1;
  while i <= Length(s) do
  begin
    if inStr then
    begin
      if s[i] = '\' then Inc(i)
      else if s[i] = '"' then inStr := False;
    end
    else if s[i] = '"' then inStr := True
    else if s[i] = '(' then Inc(depth)
    else if s[i] = ')' then Dec(depth)
    else if (s[i] = ',') and (depth = 0) then
    begin
      if n = k then begin Result := GasTrim(Copy(s, start, i - start)); Exit; end;
      Inc(n);
      start := i + 1;
    end;
    Inc(i);
  end;
  if n = k then Result := GasTrim(Copy(s, start, Length(s) - start + 1));
end;

function GasSplitCount(const s: AnsiString): Integer;
var i, depth, n: Integer; inStr: Boolean;
begin
  if GasTrim(s) = '' then begin Result := 0; Exit; end;
  depth := 0; n := 1; inStr := False;
  i := 1;
  while i <= Length(s) do
  begin
    if inStr then
    begin
      if s[i] = '\' then Inc(i)
      else if s[i] = '"' then inStr := False;
    end
    else if s[i] = '"' then inStr := True
    else if s[i] = '(' then Inc(depth)
    else if s[i] = ')' then Dec(depth)
    else if (s[i] = ',') and (depth = 0) then Inc(n);
    Inc(i);
  end;
  Result := n;
end;

{ ---- sections ---- }

function GasFindSec(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to GasSecCount - 1 do
    if GasSecName[i] = nm then begin Result := i; Exit; end;
end;

function GasAddSec(const nm: AnsiString; typ, flags: Integer): Integer;
var k: Integer;
begin
  k := GasSecCount;
  Inc(GasSecCount);
  SetLength(GasSecName, GasSecCount);
  SetLength(GasSecData, GasSecCount);
  SetLength(GasSecLen, GasSecCount);
  SetLength(GasSecSize, GasSecCount);
  SetLength(GasSecType, GasSecCount);
  SetLength(GasSecFlags, GasSecCount);
  SetLength(GasSecAlign, GasSecCount);
  SetLength(GasSecTailData, GasSecCount);
  SetLength(GasSecFrag, GasSecCount);
  SetLength(GasSecEntSize, GasSecCount);
  GasSecEntSize[k] := 0;
  GasSecName[k] := nm;
  GasSecData[k] := '';
  GasSecLen[k] := 0;
  GasSecSize[k] := 0;
  GasSecType[k] := typ;
  GasSecFlags[k] := flags;
  GasSecAlign[k] := 1;
  GasSecTailData[k] := False;
  GasSecFrag[k] := 0;
  Result := k;
end;

function GasStartsWith(const s, p: AnsiString): Boolean;
begin
  Result := (Length(s) >= Length(p)) and (Copy(s, 1, Length(p)) = p);
end;

{ The section a bare name means, gas's defaults by name. }
{ Subsections (`.data 1`): a section's bytes are in subsection order in gas.
  pxx appends in source order, which is the same layout whenever a section
  only ever receives bytes in ONE subsection -- GRUB's gdb/i386/machdep.S
  builds its trap vector in `.data 1` and nothing else in .data. So the
  number is accepted, each section remembers which subsection filled it, and
  a second one with bytes is refused by name rather than laid out wrong.
  feature-gas-data-subsections }
var
  GasSubOwner: array of Int64;   { per section: the subsection holding its bytes, -1 none }
  GasSubCur: Int64;              { the current section's subsection }
  GasSubPending: Int64;          { set by `.data N` for the next switch }
  GasSubEnterLen: Int64;         { the current section's size when it was entered }

function GasSubSecLen: Int64;   { GasCurOff, which is declared later }
begin
  if GasCur >= GasSecCount then begin Result := 0; Exit; end;
  if GasSecType[GasCur] = 8 then Result := GasSecSize[GasCur]
  else Result := GasSecLen[GasCur];
end;

procedure GasSubClose;
var k, old: Integer;
begin
  if GasSubSecLen <= GasSubEnterLen then Exit;
  if GasCur >= Length(GasSubOwner) then
  begin
    old := Length(GasSubOwner);
    SetLength(GasSubOwner, GasCur + 16);
    for k := old to GasCur + 15 do GasSubOwner[k] := -1;
  end;
  if GasSubOwner[GasCur] < 0 then GasSubOwner[GasCur] := GasSubCur
  else if GasSubOwner[GasCur] <> GasSubCur then
    GasError('a section filled in subsections ' + AInt64ToStr(GasSubOwner[GasCur]) + ' and '
             + AInt64ToStr(GasSubCur) + ': subsection ordering is not supported');
end;

procedure GasSubOpen(sub: Int64);
begin
  GasSubCur := sub;
  GasSubEnterLen := GasSubSecLen;
end;

{ nm is the special section p, or p followed by `.` and more }
function GasSpecialName(const nm, p: AnsiString): Boolean;
begin
  Result := (nm = p) or ((Length(nm) > Length(p)) and (Copy(nm, 1, Length(p)) = p) and
            (nm[Length(p) + 1] = '.'));
end;

procedure GasSwitchTo(const nm: AnsiString; const flagStr, typStr: AnsiString; haveFlags: Boolean);
var k, typ, flags, i: Integer;
begin
  k := GasFindSec(nm);
  if k < 0 then
  begin
    typ := 1; flags := 2;
    if GasStartsWith(nm, '.text') then flags := 6
    else if GasStartsWith(nm, '.data') then flags := 3
    else if GasStartsWith(nm, '.bss') then begin flags := 3; typ := 8; end
    else if GasStartsWith(nm, '.rodata') then flags := 2
    else if GasStartsWith(nm, '.note') then begin flags := 0; if nm <> '.note.GNU-stack' then typ := 7; end
    else if (nm = '.init') or (nm = '.fini') then flags := 6   { code, as gas has them }
    else if GasStartsWith(nm, '.init_array') then begin flags := 3; typ := 14; end
    else if GasStartsWith(nm, '.fini_array') then begin flags := 3; typ := 15; end
    else if not haveFlags then flags := 0;
    if haveFlags then
    begin
      flags := 0;
      for i := 1 to Length(flagStr) do
        case flagStr[i] of
          'a': flags := flags or 2;
          'w': flags := flags or 1;
          'x': flags := flags or 4;
          'M': flags := flags or $10;
          'S': flags := flags or $20;
          'G', 'T', 'o', 'R', 'd', 'e': ;
        else
          GasError('section flag ''' + flagStr[i] + ''' is not supported');
        end;
      { a special section's name, alone or followed by `.`, brings its
        attributes, as gas has them: `.section .data..relocate_kernel,"a"`
        is writable (Linux's relocate_kernel_64.S, whose data kexec writes).
        feature-nodisx-linux-recipe }
      if GasSpecialName(nm, '.data') or GasSpecialName(nm, '.data1') then flags := flags or 3
      else if GasSpecialName(nm, '.bss') then flags := flags or 3
      else if GasSpecialName(nm, '.text') then flags := flags or 6
      else if GasSpecialName(nm, '.rodata') or GasSpecialName(nm, '.rodata1') then flags := flags or 2
      else if GasSpecialName(nm, '.init_array') or GasSpecialName(nm, '.fini_array') or
              GasSpecialName(nm, '.preinit_array') then flags := flags or 3;
    end;
    if typStr <> '' then
    begin
      if (typStr = 'progbits') then typ := 1
      else if typStr = 'nobits' then typ := 8
      else if typStr = 'note' then typ := 7
      else if typStr = 'init_array' then typ := 14
      else if typStr = 'fini_array' then typ := 15
      { SHT_X86_64_UNWIND, what gas gives .eh_frame on x86-64 (libffi's
        unix64.S writes its own). feature-gas-what-libffi-x86-assembly-needs }
      else if typStr = 'unwind' then typ := $70000001
      else GasError('section type @' + typStr + ' is not supported');
    end;
    k := GasAddSec(nm, typ, flags);
    if (flags and $10) <> 0 then GasSecEntSize[k] := GasPendingEntSize;
  end;
  GasPendingEntSize := 0;
  GasSubClose;
  if k <> GasCur then begin GasPrev := GasCur; GasCur := k; end;
  GasSubOpen(GasSubPending);
  GasSubPending := 0;
end;

function GasSecIsExec(k: Integer): Boolean;
begin
  Result := (GasSecFlags[k] and 4) <> 0;
end;

function GasCurOff: Int64;
begin
  if GasSecType[GasCur] = 8 then Result := GasSecSize[GasCur]
  else Result := GasSecLen[GasCur];
end;

{ room for n more bytes in the current section's buffer }
procedure GasSecRoom(n: Int64);
var cap: Int64;
begin
  if GasSecLen[GasCur] + n <= Length(GasSecData[GasCur]) then Exit;
  cap := 2 * Int64(Length(GasSecData[GasCur]));
  if cap < 4096 then cap := 4096;
  while cap < GasSecLen[GasCur] + n do cap := cap * 2;
  SetLength(GasSecData[GasCur], Integer(cap));
end;

procedure GasSecPutStr(const t: AnsiString);
var i: Integer;
begin
  if t = '' then Exit;
  GasSecRoom(Length(t));
  for i := 1 to Length(t) do
    GasSecData[GasCur][Integer(GasSecLen[GasCur]) + i] := t[i];
  GasSecLen[GasCur] := GasSecLen[GasCur] + Length(t);
end;

procedure GasEmitByte(b: Integer);
begin
  if GasSecType[GasCur] = 8 then
  begin
    if (b and $FF) <> 0 then
      GasError('a nonzero byte in ' + GasSecName[GasCur] + ', which has no contents (@nobits)');
    GasSecSize[GasCur] := GasSecSize[GasCur] + 1;
    Exit;
  end;
  GasSecRoom(1);
  GasSecLen[GasCur] := GasSecLen[GasCur] + 1;
  GasSecData[GasCur][Integer(GasSecLen[GasCur])] := Chr(b and $FF);
  GasSecTailData[GasCur] := GasInData;
end;

procedure GasEmitLE(v: Int64; n: Integer);
var i: Integer;
begin
  for i := 0 to n - 1 do
    GasEmitByte(Integer((v shr (8 * i)) and $FF));
end;

procedure GasEmitFill(count: Int64; fill: Integer);
var chunk: AnsiString; k: Integer;
begin
  if count <= 0 then Exit;
  if GasSecType[GasCur] = 8 then
  begin
    if fill <> 0 then GasError('a nonzero fill in a @nobits section');
    GasSecSize[GasCur] := GasSecSize[GasCur] + count;
    Exit;
  end;
  if count > 64 * 1024 * 1024 then GasError('a fill of ' + AIntToStr(count) + ' bytes');
  SetLength(chunk, Integer(count));
  for k := 1 to Integer(count) do chunk[k] := Chr(fill and $FF);
  GasSecPutStr(chunk);
  GasSecTailData[GasCur] := GasInData;
end;

procedure GasPatch(sec: Integer; pos, v: Int64; n: Integer);
var i: Integer;
begin
  { in place: through a local copy, the section's string had two references
    and every patch copied all of it }
  for i := 0 to n - 1 do
    GasSecData[sec][Integer(pos) + 1 + i] := Chr(Integer((v shr (8 * i)) and $FF));
end;

{ gas's code padding (binutils 2.4x, no -march): the longest nop of the
  mode, M bytes, repeated, with the remainder's nop first; a pad of 3*M or
  more in 16- and 32-bit code (8*M = 88 in 64-bit) starts with a jmp over
  the rest (eb rel8, or e9 when that does not reach). Measured against
  as --32/--64 and .code16. feature-gas-nop-padding-as-gas }
function GasNop(mode, len: Integer): AnsiString;
const
  N16: array[1..5] of AnsiString = (#$90, #$89#$F6, #$8D#$74#$00, #$8D#$B4#$00#$00,
    #$2E#$8D#$B4#$00#$00);
  N32: array[1..8] of AnsiString = (#$90, #$66#$90, #$8D#$76#$00, #$8D#$74#$26#$00,
    #$2E#$8D#$74#$26#$00, #$8D#$B6#$00#$00#$00#$00, #$8D#$B4#$26#$00#$00#$00#$00,
    #$2E#$8D#$B4#$26#$00#$00#$00#$00);
  N64: array[1..11] of AnsiString = (#$90, #$66#$90, #$0F#$1F#$00, #$0F#$1F#$40#$00,
    #$0F#$1F#$44#$00#$00, #$66#$0F#$1F#$44#$00#$00, #$0F#$1F#$80#$00#$00#$00#$00,
    #$0F#$1F#$84#$00#$00#$00#$00#$00, #$66#$0F#$1F#$84#$00#$00#$00#$00#$00,
    #$66#$2E#$0F#$1F#$84#$00#$00#$00#$00#$00, #$66#$66#$2E#$0F#$1F#$84#$00#$00#$00#$00#$00);
begin
  if mode = 16 then Result := N16[len]
  else if mode = 32 then Result := N32[len]
  else Result := N64[len];
end;

function GasNopRun(mode: Integer; count: Int64): AnsiString;
var m, r: Integer; t, big: AnsiString;
begin
  if mode = 16 then m := 5 else if mode = 32 then m := 8 else m := 11;
  t := '';
  r := Integer(count mod m);
  if r > 0 then t := GasNop(mode, r);
  big := GasNop(mode, m);
  while count >= m do begin t := t + big; count := count - m; end;
  Result := t;
end;

function GasNopPad(mode: Integer; count: Int64): AnsiString;
var m, lim: Integer; w: Int64;
begin
  if mode = 16 then m := 5 else if mode = 32 then m := 8 else m := 11;
  if mode = 64 then lim := 8 * m else lim := 3 * m;
  if count >= lim then
  begin
    if count - 2 <= 127 then
      Result := #$EB + Chr(Integer(count - 2)) + GasNopRun(mode, count - 2)
    else
    begin
      if mode = 16 then w := 3 else w := 5;
      Result := #$E9 + Chr(Integer((count - w) and $FF)) + Chr(Integer(((count - w) shr 8) and $FF));
      if w = 5 then
        Result := Result + Chr(Integer(((count - w) shr 16) and $FF)) + Chr(Integer(((count - w) shr 24) and $FF));
      Result := Result + GasNopRun(mode, count - w);
    end;
  end
  else Result := GasNopRun(mode, count);
end;

procedure GasAlign(a: Int64; fill: Integer; useFill: Boolean; maxSkip: Int64);
var off, pad: Int64; f, mode: Integer; t: AnsiString;
begin
  if a <= 1 then Exit;
  if (a and (a - 1)) <> 0 then GasError('alignment ' + AIntToStr(a) + ' is not a power of two');
  if a > GasSecAlign[GasCur] then GasSecAlign[GasCur] := Integer(a);
  Inc(GasSecFrag[GasCur]);
  off := GasCurOff;
  pad := (a - (off mod a)) mod a;
  { the third operand: skip the alignment when it needs more than that }
  if (maxSkip >= 0) and (pad > maxSkip) then Exit;
  f := fill;
  { an explicit 0x90 fill in code is gas's nop padding, long nops and all
    (`.balign 16, 0x90` in Linux's SYM_FUNC_START) }
  if useFill and (fill = $90) and (not GasA64) and GasSecIsExec(GasCur) and (GasSecType[GasCur] <> 8) then
    useFill := False;
  if GasA64 and (not useFill) and GasSecIsExec(GasCur) and (GasSecType[GasCur] <> 8) and (pad > 0) then
  begin
    { zeros up to a word, then nop words (d503201f), as gas does }
    GasEmitFill(pad mod 4, 0);
    pad := pad - pad mod 4;
    while pad > 0 do begin GasEmitLE($D503201F, 4); pad := pad - 4; end;
    GasSecTailData[GasCur] := False;
    Exit;
  end;
  if (not useFill) and GasSecIsExec(GasCur) and (GasSecType[GasCur] <> 8) and (pad > 0) then
  begin
    { the pattern follows the OBJECT, not .code32: gas pads .code32 inside
      an x86-64 object with its 64-bit nops (GRUB efi relocator32.S) }
    if GasCode16 then mode := 16 else if GasElf32 then mode := 32 else mode := 64;
    t := '';
    if GasSecTailData[GasCur] then begin t := #$90; Dec(pad); end;
    t := t + GasNopPad(mode, pad);
    GasInData := False;
    GasSecPutStr(t);
    GasSecTailData[GasCur] := False;
    Exit;
  end;
  GasEmitFill(pad, f);
end;

{ ---- symbols ---- }

function GasHashName(const s: AnsiString): Integer;
var i: Integer; h: Int64;
begin
  h := 5381;
  for i := 1 to Length(s) do h := ((h * 33) xor Ord(s[i])) and $FFFFFF;
  Result := Integer(h and (GAS_SYM_HASH - 1));
end;

function GasNewSym(const nm: AnsiString; hidden: Boolean): Integer;
var k, h, cap: Integer;
begin
  k := GasSymCount;
  Inc(GasSymCount);
  { by doubling, as GasAddFix: one element at a time copied all eighteen
    arrays per symbol, quadratic in a file's labels (gcc 4.8.5's insn-recog.s
    from g++ 4.7.4, 15 MB, went past 20 GB). The arrays outlive a pass, so
    every field is set below, never left to SetLength's zero fill. }
  if GasSymCount > Length(GasSymName) then
  begin
    cap := 2 * Length(GasSymName);
    if cap < 256 then cap := 256;
    SetLength(GasSymName, cap);
    SetLength(GasSymSec, cap);
    SetLength(GasSymVal, cap);
    SetLength(GasSymEqP, cap);
    SetLength(GasSymEqM, cap);
    SetLength(GasSymGlobal, cap);
    SetLength(GasSymWeak, cap);
    SetLength(GasSymHidden, cap);
    SetLength(GasSymUsed, cap);
    SetLength(GasSymType, cap);
    SetLength(GasSymComSize, cap);
    SetLength(GasSymSz, cap);
    SetLength(GasSymAlias, cap);
    SetLength(GasSymComAlign, cap);
    SetLength(GasSymLocalDecl, cap);
    SetLength(GasSymFrag, cap);
    SetLength(GasSymNext, cap);
    SetLength(GasSymOut, cap);
  end;
  GasSymEqP[k] := -1; GasSymEqM[k] := -1;
  GasSymComSize[k] := 0; GasSymComAlign[k] := 0; GasSymSz[k] := 0; GasSymLocalDecl[k] := False;
  GasSymAlias[k] := -1;
  GasSymFrag[k] := -1;
  GasSymName[k] := nm;
  GasSymSec[k] := -1;
  GasSymVal[k] := 0;
  GasSymGlobal[k] := False;
  GasSymWeak[k] := False;
  GasSymHidden[k] := hidden;
  GasSymUsed[k] := False;
  GasSymType[k] := 0;
  GasSymOut[k] := 0;
  GasSymNext[k] := -1;
  if not hidden then
  begin
    h := GasHashName(nm);
    GasSymNext[k] := GasSymHead[h];
    GasSymHead[h] := k;
  end;
  Result := k;
end;

function GasSym(const nm: AnsiString): Integer;
var k: Integer;
begin
  k := GasSymHead[GasHashName(nm)];
  while k >= 0 do
  begin
    if GasSymName[k] = nm then begin Result := k; Exit; end;
    k := GasSymNext[k];
  end;
  Result := GasNewSym(nm, False);
end;

procedure GasDefine(k: Integer);
begin
  if GasSymSec[k] <> -1 then
    GasError('symbol ''' + GasSymName[k] + ''' is already defined');
  GasSymSec[k] := GasCur;
  GasSymVal[k] := GasCurOff;
  GasSymFrag[k] := GasSecFrag[GasCur];
end;

{ A local label `N:`. `Nb` is the newest definition, `Nf` the next one: a
  forward reference makes the symbol the next definition will take. }
function GasNumSlot(n: Integer): Integer;
var i: Integer;
begin
  for i := 0 to GasNumCount - 1 do
    if GasNumN[i] = n then begin Result := i; Exit; end;
  i := GasNumCount;
  Inc(GasNumCount);
  SetLength(GasNumN, GasNumCount);
  SetLength(GasNumLast, GasNumCount);
  SetLength(GasNumFwd, GasNumCount);
  GasNumN[i] := n;
  GasNumLast[i] := -1;
  GasNumFwd[i] := -1;
  Result := i;
end;

procedure GasDefineNum(n: Integer);
var s, k: Integer;
begin
  s := GasNumSlot(n);
  k := GasNumFwd[s];
  if k < 0 then k := GasNewSym(AIntToStr(n) + ':', True);
  GasNumFwd[s] := -1;
  GasDefine(k);
  GasNumLast[s] := k;
end;

function GasNumRef(n: Integer; fwd: Boolean): Integer;
var s: Integer;
begin
  s := GasNumSlot(n);
  if fwd then
  begin
    if GasNumFwd[s] < 0 then GasNumFwd[s] := GasNewSym(AIntToStr(n) + 'f', True);
    Result := GasNumFwd[s];
  end
  else
  begin
    if GasNumLast[s] < 0 then GasError(AIntToStr(n) + 'b: no label ' + AIntToStr(n) + ': precedes it');
    Result := GasNumLast[s];
  end;
end;

{ ---- expressions: value = c + P - M ---- }

procedure GasExpr(var c: Int64; var p, m: Integer); forward;

procedure GasExSkip;
begin
  while (GasExPos <= Length(GasEx)) and ((GasEx[GasExPos] = ' ') or (GasEx[GasExPos] = #9)) do
    Inc(GasExPos);
end;

function GasExPeek: Char;
begin
  GasExSkip;
  if GasExPos > Length(GasEx) then Result := #0 else Result := GasEx[GasExPos];
end;

function GasExPeek2: Char;
begin
  if GasExPos + 1 > Length(GasEx) then Result := #0 else Result := GasEx[GasExPos + 1];
end;

{ A difference of two labels that is not known yet where a constant is
  needed: Linux's ALTERNATIVE pads the original code with
  `.skip -(((744f-743f)-(741b-740b)) > 0) * ((744f-743f)-(741b-740b))`,
  744f/743f being the replacement, later in .altinstr_replacement. It reads
  as the difference the previous pass ended with (0 on the first), and is
  recorded; GasAssemble runs the pass again until every recorded difference
  is what the labels came to. Labels in two sections stay an error.
  feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
function GasProvFold(var c: Int64; var p, m: Integer): Boolean;
var v: Int64;
begin
  Result := False;
  if (p < 0) or (m < 0) then Exit;
  if (GasSymSec[p] >= 0) and (GasSymSec[m] >= 0) then
  begin
    if GasSymSec[p] <> GasSymSec[m] then Exit;
    v := GasSymVal[p] - GasSymVal[m];
  end
  else if (p < GasOldN) and (m < GasOldN) and (GasOldSec[p] >= 0) and (GasOldSec[p] = GasOldSec[m]) then
    v := GasOldVal[p] - GasOldVal[m]
  else v := 0;
  if GasPvN >= Length(GasPvP) then
  begin
    SetLength(GasPvP, 2 * GasPvN + 16);
    SetLength(GasPvM, 2 * GasPvN + 16);
    SetLength(GasPvV, 2 * GasPvN + 16);
  end;
  GasPvP[GasPvN] := p; GasPvM[GasPvN] := m; GasPvV[GasPvN] := v;
  Inc(GasPvN);
  c := c + v;
  p := -1; m := -1;
  Result := True;
end;

procedure GasNeedConst(var c: Int64; var p, m: Integer; const op: AnsiString);
begin
  if (p >= 0) and (m >= 0) and GasProvFold(c, p, m) then Exit;
  if (p >= 0) or (m >= 0) then
    GasError('operator ' + op + ' applied to a symbol''s address; only + and - may be');
end;

{ An equate (name = constant) reads as its constant. }
procedure GasFoldEquate(var c: Int64; var p: Integer);
begin
  if (p >= 0) and (GasSymSec[p] = -2) then
  begin
    c := c + GasSymVal[p];
    p := -1;
  end;
end;

procedure GasExPrimary(var c: Int64; var p, m: Integer);
var ch: Char; st, n: Integer; nm: AnsiString; v: Int64; d: Integer; t: Integer;
begin
  c := 0; p := -1; m := -1;
  ch := GasExPeek;
  if ch = '(' then
  begin
    Inc(GasExPos);
    GasExpr(c, p, m);
    if GasExPeek <> ')' then GasError('expected ) in expression: ' + GasEx);
    Inc(GasExPos);
    Exit;
  end;
  if ch = '''' then
  begin
    { 'c : a character constant (gas also accepts a closing quote) }
    Inc(GasExPos);
    if GasExPos > Length(GasEx) then GasError('character constant at end of line');
    if GasEx[GasExPos] = '\' then
    begin
      Inc(GasExPos);
      case GasEx[GasExPos] of
        'n': c := 10; 't': c := 9; 'r': c := 13; '0': c := 0;
      else c := Ord(GasEx[GasExPos]);
      end;
    end
    else c := Ord(GasEx[GasExPos]);
    Inc(GasExPos);
    if (GasExPos <= Length(GasEx)) and (GasEx[GasExPos] = '''') then Inc(GasExPos);
    Exit;
  end;
  if GasIsDigit(ch) then
  begin
    st := GasExPos;
    { a local label reference: digits then b/f, not followed by more of a word }
    n := GasExPos;
    while (n <= Length(GasEx)) and GasIsDigit(GasEx[n]) do Inc(n);
    if (n <= Length(GasEx)) and ((GasEx[n] = 'b') or (GasEx[n] = 'f')) and
       ((n + 1 > Length(GasEx)) or not GasIsIdChar(GasEx[n + 1])) and
       not ((GasEx[st] = '0') and (n = st + 1) and (GasEx[n] = 'b') and
            (n + 1 <= Length(GasEx)) and GasIsDigit(GasEx[n + 1])) then
    begin
      t := 0;
      while GasExPos < n do begin t := t * 10 + (Ord(GasEx[GasExPos]) - 48); Inc(GasExPos); end;
      p := GasNumRef(t, GasEx[n] = 'f');
      GasExPos := n + 1;
      Exit;
    end;
    v := 0;
    if (ch = '0') and ((GasExPeek2 = 'x') or (GasExPeek2 = 'X')) then
    begin
      GasExPos := GasExPos + 2;
      while GasExPos <= Length(GasEx) do
      begin
        ch := GasEx[GasExPos];
        if GasIsDigit(ch) then d := Ord(ch) - 48
        else if (ch >= 'a') and (ch <= 'f') then d := Ord(ch) - 87
        else if (ch >= 'A') and (ch <= 'F') then d := Ord(ch) - 55
        else Break;
        v := (v shl 4) or d;
        Inc(GasExPos);
      end;
    end
    else if (ch = '0') and ((GasExPeek2 = 'b') or (GasExPeek2 = 'B')) then
    begin
      GasExPos := GasExPos + 2;
      while (GasExPos <= Length(GasEx)) and ((GasEx[GasExPos] = '0') or (GasEx[GasExPos] = '1')) do
      begin
        v := (v shl 1) or (Ord(GasEx[GasExPos]) - 48);
        Inc(GasExPos);
      end;
    end
    else if (ch = '0') and GasIsDigit(GasExPeek2) then
    begin
      Inc(GasExPos);
      while (GasExPos <= Length(GasEx)) and (GasEx[GasExPos] >= '0') and (GasEx[GasExPos] <= '7') do
      begin
        v := (v shl 3) or (Ord(GasEx[GasExPos]) - 48);
        Inc(GasExPos);
      end;
    end
    else
      while (GasExPos <= Length(GasEx)) and GasIsDigit(GasEx[GasExPos]) do
      begin
        v := v * 10 + (Ord(GasEx[GasExPos]) - 48);
        Inc(GasExPos);
      end;
    { C's suffixes, which gas takes and drops: Linux's trampoline_64.S
      `andl $0x0700a169U, %edx` (a constant from a C header) }
    while (GasExPos <= Length(GasEx)) and (GasEx[GasExPos] in ['u', 'U', 'l', 'L']) do Inc(GasExPos);
    if (GasExPos <= Length(GasEx)) and GasIsIdChar(GasEx[GasExPos]) then
      GasError('malformed number in expression: ' + GasEx);
    c := v;
    Exit;
  end;
  if GasIsIdStart(ch) then
  begin
    st := GasExPos;
    while (GasExPos <= Length(GasEx)) and GasIsIdChar(GasEx[GasExPos]) do Inc(GasExPos);
    nm := Copy(GasEx, st, GasExPos - st);
    if nm = '.' then
    begin
      { the current location }
      Inc(GasTmpCount);
      p := GasNewSym('.', True);
      GasSymSec[p] := GasCur;
      GasSymVal[p] := GasCurOff;
      GasSymFrag[p] := GasSecFrag[GasCur];
      Exit;
    end;
    p := GasSym(nm);
    GasFoldEquate(c, p);
    if (GasExPos <= Length(GasEx)) and (GasEx[GasExPos] = '@') then
    begin
      Inc(GasExPos);
      st := GasExPos;
      while (GasExPos <= Length(GasEx)) and GasIsIdChar(GasEx[GasExPos]) do Inc(GasExPos);
      nm := Copy(GasEx, st, GasExPos - st);
      if CaseEqual(nm, 'PLT') and GasExPltOk then GasExReloc := 1
      else if CaseEqual(nm, 'GOTPCREL') and GasExGotOk then GasExReloc := 2
      else if CaseEqual(nm, 'GOTOFF') and GasExGotOffOk then GasExReloc := 3
      else GasError('the relocation @' + nm + ' is not supported here: ' + GasEx);
    end;
    Exit;
  end;
  { a register compared with a register: `.if \reg == %rsp` in Linux's
    entry macros (calling.h, head_64.S). It reads as a value of its own
    name; GasEval refuses one that is not an operand of a comparison. }
  if ch = '%' then
  begin
    Inc(GasExPos);
    st := GasExPos;
    while (GasExPos <= Length(GasEx)) and GasIsIdChar(GasEx[GasExPos]) do Inc(GasExPos);
    if GasExPos = st then GasError('a register where an expression was expected: ' + GasEx);
    nm := GasLower(Copy(GasEx, st, GasExPos - st));
    c := $5E000000;
    for t := 1 to Length(nm) do c := (c * 31 + Ord(nm[t])) and $FFFFFFFFFFFF;
    Inc(GasExRegs);
    Exit;
  end;
  GasError('cannot read the expression: ' + GasEx);
end;

procedure GasExUnary(var c: Int64; var p, m: Integer);
var ch: Char; t: Integer;
begin
  ch := GasExPeek;
  if ch = '-' then
  begin
    Inc(GasExPos);
    GasExUnary(c, p, m);
    c := -c;
    t := p; p := m; m := t;
    Exit;
  end;
  if ch = '+' then begin Inc(GasExPos); GasExUnary(c, p, m); Exit; end;
  if ch = '~' then
  begin
    Inc(GasExPos); GasExUnary(c, p, m); GasNeedConst(c, p, m, '~'); c := not c; Exit;
  end;
  if ch = '!' then
  begin
    Inc(GasExPos); GasExUnary(c, p, m); GasNeedConst(c, p, m, '!');
    if c = 0 then c := 1 else c := 0;
    Exit;
  end;
  GasExPrimary(c, p, m);
end;

procedure GasExMul(var c: Int64; var p, m: Integer);
var c2: Int64; p2, m2: Integer; ch, ch2: Char;
begin
  GasExUnary(c, p, m);
  while True do
  begin
    ch := GasExPeek; ch2 := GasExPeek2;
    if (ch = '*') or (ch = '/') or (ch = '%') then
    begin
      Inc(GasExPos);
      GasExUnary(c2, p2, m2);
      GasNeedConst(c, p, m, ch); GasNeedConst(c2, p2, m2, ch);
      if ch = '*' then c := c * c2
      else
      begin
        if c2 = 0 then GasError('division by zero in expression: ' + GasEx);
        if ch = '/' then c := c div c2 else c := c mod c2;
      end;
    end
    else if ((ch = '<') and (ch2 = '<')) or ((ch = '>') and (ch2 = '>')) then
    begin
      GasExPos := GasExPos + 2;
      GasExUnary(c2, p2, m2);
      GasNeedConst(c, p, m, ch + ch2); GasNeedConst(c2, p2, m2, ch + ch2);
      if ch = '<' then c := c shl Integer(c2)
      { gas shifts right logically, as an unsigned 64-bit value: -16 >> 2
        is 0x3ffffffffffffffc (Linux's GENMASK_ULL, ~0 >> N in
        arch/x86/virt/vmx/tdx/seamcall.S). feature-nodisx-linux-recipe }
      else c := Int64(QWord(c) shr Integer(c2));
    end
    else Break;
  end;
end;

procedure GasExBit(var c: Int64; var p, m: Integer);
var c2: Int64; p2, m2: Integer; ch: Char;
begin
  GasExMul(c, p, m);
  while True do
  begin
    ch := GasExPeek;
    if ((ch = '|') and (GasExPeek2 <> '|')) or ((ch = '&') and (GasExPeek2 <> '&')) or (ch = '^') or
       ((ch = '!') and (GasExPeek2 <> '=')) then
    begin
      Inc(GasExPos);
      GasExMul(c2, p2, m2);
      GasNeedConst(c, p, m, ch); GasNeedConst(c2, p2, m2, ch);
      if ch = '|' then c := c or c2
      else if ch = '&' then c := c and c2
      else if ch = '^' then c := c xor c2
      else c := c or (not c2);
    end
    else Break;
  end;
end;

procedure GasExAdd(var c: Int64; var p, m: Integer);
var c2: Int64; p2, m2, t: Integer; ch: Char;
begin
  GasExBit(c, p, m);
  while True do
  begin
    ch := GasExPeek;
    if (ch = '+') or (ch = '-') then
    begin
      Inc(GasExPos);
      GasExBit(c2, p2, m2);
      if ch = '-' then
      begin
        c2 := -c2;
        t := p2; p2 := m2; m2 := t;
      end;
      c := c + c2;
      { combine: at most one symbol each side survives; a +s and -s of the
        SAME symbol cancel }
      if (p2 >= 0) and (m >= 0) and (p2 = m) then begin p2 := -1; m := -1; end;
      if (m2 >= 0) and (p >= 0) and (m2 = p) then begin m2 := -1; p := -1; end;
      if p2 >= 0 then
      begin
        if p >= 0 then GasError('the sum of two symbols'' addresses: ' + GasEx);
        p := p2;
      end;
      if m2 >= 0 then
      begin
        if m >= 0 then GasError('two symbols subtracted: ' + GasEx);
        m := m2;
      end;
      { a difference already known in one section folds now }
      if (p >= 0) and (m >= 0) and (GasSymSec[p] >= 0) and (GasSymSec[p] = GasSymSec[m]) and
         ((not GasEvalSizing) or (GasSymFrag[p] = GasSymFrag[m])) then
      begin
        c := c + GasSymVal[p] - GasSymVal[m];
        p := -1; m := -1;
      end;
    end
    else Break;
  end;
end;

{ comparisons: == != <> < > <= >=, true is -1 as in gas (for .if; GRUB's
  gdb/i386/machdep.S `.if END-BEG > 0`). feature-gas-conditional-assembly }
procedure GasExCmp(var c: Int64; var p, m: Integer);
var c2: Int64; p2, m2, r0: Integer; ch, ch2: Char; op: AnsiString; t: Boolean;
begin
  r0 := GasExRegs;
  GasExAdd(c, p, m);
  while True do
  begin
    ch := GasExPeek; ch2 := GasExPeek2;
    op := '';
    if (ch = '=') and (ch2 = '=') then op := '=='
    else if (ch = '!') and (ch2 = '=') then op := '!='
    else if (ch = '<') and (ch2 = '>') then op := '!='
    else if (ch = '<') and (ch2 = '=') then op := '<='
    else if (ch = '>') and (ch2 = '=') then op := '>='
    else if (ch = '<') and (ch2 <> '<') then op := '<'
    else if (ch = '>') and (ch2 <> '>') then op := '>';
    if op = '' then Break;
    if (Length(op) = 2) then GasExPos := GasExPos + 2 else Inc(GasExPos);
    GasExAdd(c2, p2, m2);
    GasNeedConst(c, p, m, op); GasNeedConst(c2, p2, m2, op);
    if op = '==' then t := c = c2
    else if op = '!=' then t := c <> c2
    else if op = '<=' then t := c <= c2
    else if op = '>=' then t := c >= c2
    else if op = '<' then t := c < c2
    else t := c > c2;
    if t then c := -1 else c := 0;
    { registers compared: allowed }
    GasExRegsCmp := GasExRegsCmp + GasExRegs - r0;
    r0 := GasExRegs;
  end;
end;

procedure GasExpr(var c: Int64; var p, m: Integer);
var c2: Int64; p2, m2: Integer; ch: Char;
begin
  GasExCmp(c, p, m);
  while True do
  begin
    ch := GasExPeek;
    if ((ch = '&') or (ch = '|')) and (GasExPeek2 = ch) then
    begin
      GasExPos := GasExPos + 2;
      GasExCmp(c2, p2, m2);
      GasNeedConst(c, p, m, ch + ch); GasNeedConst(c2, p2, m2, ch + ch);
      if ch = '&' then c := Ord((c <> 0) and (c2 <> 0)) else c := Ord((c <> 0) or (c2 <> 0));
    end
    else Break;
  end;
end;

procedure GasEval(const s: AnsiString; var c: Int64; var p, m: Integer);
var saveEx: AnsiString; savePos, saveRegs, saveCmp: Integer;
begin
  saveEx := GasEx; savePos := GasExPos;
  saveRegs := GasExRegs; saveCmp := GasExRegsCmp;
  GasExRegs := 0; GasExRegsCmp := 0;
  GasEx := s;
  GasExPos := 1;
  GasExpr(c, p, m);
  GasExSkip;
  if GasExPos <= Length(GasEx) then GasError('trailing text in expression: ' + s);
  if GasExRegs > GasExRegsCmp then GasError('a register where an expression was expected: ' + s);
  GasExRegs := saveRegs; GasExRegsCmp := saveCmp;
  GasEx := saveEx; GasExPos := savePos;
end;

function GasEvalConst(const s: AnsiString): Int64;
var c: Int64; p, m: Integer;
begin
  GasEval(s, c, p, m);
  if (p >= 0) and (m >= 0) then GasProvFold(c, p, m);
  if (p >= 0) or (m >= 0) then GasError('a constant is needed here, not an address: ' + s);
  Result := c;
end;

{ ---- fixups ---- }

procedure GasAddFix(sec: Integer; pos: Int64; size, kind: Integer; c: Int64; p, m: Integer; insnEnd: Int64);
var k, cap: Integer;
begin
  k := GasFixCount;
  Inc(GasFixCount);
  { the arrays grow by doubling: one element at a time copied all ten of
    them per fixup, quadratic over gcc's DWARF (libbid's bid64_div.s, 160k
    lines, took 564 s and 8.8 GB). The count, not the length, is the size. }
  if GasFixCount > Length(GasFixSec) then
  begin
    cap := 2 * Length(GasFixSec);
    if cap < 256 then cap := 256;
    SetLength(GasFixSec, cap);
    SetLength(GasFixSize, cap);
    SetLength(GasFixKind, cap);
    SetLength(GasFixP, cap);
    SetLength(GasFixM, cap);
    SetLength(GasFixLine, cap);
    SetLength(GasFixPos, cap);
    SetLength(GasFixEnd, cap);
    SetLength(GasFixC, cap);
    SetLength(GasFixBr, cap);
  end;
  GasFixBr[k] := -1;
  GasFixSec[k] := sec;
  GasFixPos[k] := pos;
  GasFixSize[k] := size;
  GasFixKind[k] := kind;
  GasFixC[k] := c;
  GasFixP[k] := p;
  GasFixM[k] := m;
  GasFixEnd[k] := insnEnd;
  GasFixLine[k] := GasLineNo;
end;

{ A data value of n bytes: a constant now, or a fixup. }
procedure GasEmitValue(const s: AnsiString; n: Integer);
var c: Int64; p, m: Integer;
begin
  GasEval(s, c, p, m);
  if (p < 0) and (m < 0) then
  begin
    if (n < 8) and ((c >= (Int64(1) shl (8 * n))) or (c < -(Int64(1) shl (8 * n - 1)))) then
      GasError('value ' + s + ' does not fit in ' + AIntToStr(n) + ' bytes');
    GasEmitLE(c, n);
    Exit;
  end;
  if GasSecType[GasCur] = 8 then GasError('an address stored in a @nobits section');
  GasAddFix(GasCur, GasCurOff, n, GFK_ABS, c, p, m, 0);
  GasEmitLE(0, n);
end;

{ ---- strings ---- }

{ `.base64 "..."`: the bytes a base64 string decodes to (standard
  alphabet, `=` padding), as gas 2.43 reads it. gcc 15 writes a long byte
  array so: Linux's vdso-image-64.c, the vDSO image as a C array. }
procedure GasEmitBase64(const s: AnsiString);
var i, acc, nbits, v: Integer; t: AnsiString; c: Char;
begin
  t := GasTrim(s);
  if (Length(t) < 2) or (t[1] <> '"') or (t[Length(t)] <> '"') then
    GasError('.base64 expects a "string": ' + s);
  acc := 0; nbits := 0;
  for i := 2 to Length(t) - 1 do
  begin
    c := t[i];
    if (c >= 'A') and (c <= 'Z') then v := Ord(c) - Ord('A')
    else if (c >= 'a') and (c <= 'z') then v := Ord(c) - Ord('a') + 26
    else if (c >= '0') and (c <= '9') then v := Ord(c) - Ord('0') + 52
    else if c = '+' then v := 62
    else if c = '/' then v := 63
    else if c = '=' then Break
    else begin GasError('.base64: ''' + c + ''' is not a base64 digit'); v := 0; end;
    acc := ((acc shl 6) or v) and $FFFFFF;
    nbits := nbits + 6;
    if nbits >= 8 then
    begin
      nbits := nbits - 8;
      GasEmitByte((acc shr nbits) and $FF);
    end;
  end;
end;

procedure GasEmitString(const s: AnsiString; zero: Boolean);
var i, v, k: Integer; t: AnsiString;
begin
  t := GasTrim(s);
  if (Length(t) < 2) or (t[1] <> '"') or (t[Length(t)] <> '"') then
    GasError('expected a "string": ' + s);
  i := 2;
  while i < Length(t) do
  begin
    if t[i] = '\' then
    begin
      Inc(i);
      case t[i] of
        'n': GasEmitByte(10);
        't': GasEmitByte(9);
        'r': GasEmitByte(13);
        'b': GasEmitByte(8);
        'f': GasEmitByte(12);
        '\': GasEmitByte(92);
        '"': GasEmitByte(34);
        'x', 'X':
          begin
            v := 0; k := 0;
            while (i + 1 < Length(t)) and (((t[i+1] >= '0') and (t[i+1] <= '9')) or
                  ((GasLowerCh(t[i+1]) >= 'a') and (GasLowerCh(t[i+1]) <= 'f'))) do
            begin
              Inc(i);
              if t[i] <= '9' then v := v * 16 + Ord(t[i]) - 48
              else v := v * 16 + Ord(GasLowerCh(t[i])) - 87;
              Inc(k);
            end;
            GasEmitByte(v);
          end;
        '0', '1', '2', '3', '4', '5', '6', '7':
          begin
            v := Ord(t[i]) - 48; k := 1;
            while (k < 3) and (i + 1 < Length(t)) and (t[i+1] >= '0') and (t[i+1] <= '7') do
            begin
              Inc(i); v := v * 8 + Ord(t[i]) - 48; Inc(k);
            end;
            GasEmitByte(v);
          end;
      else
        GasEmitByte(Ord(t[i]));
      end;
    end
    else GasEmitByte(Ord(t[i]));
    Inc(i);
  end;
  if zero then GasEmitByte(0);
end;

{ ---- instructions ---- }

{ .code16: the operand size an instruction names -- its suffix, or the widest
  general register it writes (1, 2 or 4; 0 for none). }
function GasOpSize16(const mn, ops: AnsiString): Integer;
var base, o: AnsiString; k, n, num, sz: Integer;
begin
  Result := 0;
  if AttSplitMnemonic(mn, base, sz) and (sz <= 4) then Result := sz;
  n := GasSplitCount(ops);
  for k := 0 to n - 1 do
  begin
    o := GasTrim(GasSplitItem(ops, k));
    if (Length(o) >= 3) and (o[1] = '%') and (Pos('(', o) = 0) and (Pos(':', o) = 0) then
      if AsmRegNum(Copy(o, 2, Length(o) - 1), num, sz) and (sz <= 4) and (sz > Result) then
        Result := sz;
  end;
end;

procedure GasDelByte(var n: Integer; at: Integer);
var i: Integer;
begin
  for i := at to n - 2 do AsmBytes[i] := AsmBytes[i + 1];
  Dec(n);
end;

procedure GasInsByte(var n: Integer; at, b: Integer);
var i: Integer;
begin
  for i := n downto at + 1 do AsmBytes[i] := AsmBytes[i - 1];
  AsmBytes[at] := b;
  Inc(n);
end;

{ gas's short forms, which the shared encoder does not pick, for .code64 and
  .code32 (.code16 does its own in GasCode16Fix, where 66 means the other
  width): 81 /r with a constant that fits a signed byte -> 83 /r ib; a shift
  or rotate by a constant 1 (C0/C1 /r 01) -> D0/D1 /r; and an ALU op on
  al/ax/eax/rax with an immediate gas keeps full width (a symbol, or a
  constant that does not fit a byte) -> the accumulator form 04+8r / 05+8r
  with no ModRM. A boot sector is 512 bytes, and GRUB's boot.S `.org`s up to
  the end of it. bug-gas-uses-the-long-immediate-forms }
{ No operand of this instruction is a symbolic IMMEDIATE: the short forms
  below rewrite the immediate field, and a symbolic memory operand (its
  placeholder sits in the displacement) does not stop them, as it does not
  in gas: GRUB diskboot.S `cmpw $0, 8(%di)` is 83 7d 08 00.
  feature-gas-nop-padding-as-gas }
function GasImmConst: Boolean;
var k: Integer;
begin
  Result := True;
  for k := 0 to GasPhCount - 1 do
    if GasPhImm[k] then Result := False;
end;

procedure GasShortForms(var n: Integer; code16: Boolean);
var opc, i, k, r, rexPos, rr, rb: Integer; has66, rexW, rexB: Boolean; v: Int64;
begin
  opc := 0;
  has66 := False;
  while (opc < n) and ((AsmBytes[opc] = $66) or (AsmBytes[opc] = $F0) or (AsmBytes[opc] = $F2) or
        (AsmBytes[opc] = $F3) or (AsmBytes[opc] = $2E) or (AsmBytes[opc] = $36) or
        (AsmBytes[opc] = $3E) or (AsmBytes[opc] = $26) or (AsmBytes[opc] = $64) or
        (AsmBytes[opc] = $65)) do
  begin
    if AsmBytes[opc] = $66 then has66 := True;
    Inc(opc);
  end;
  rexW := False; rexB := False; rexPos := -1;
  if (not GasCode32) and (opc < n) and ((AsmBytes[opc] and $F0) = $40) then
  begin
    rexPos := opc;
    rexW := (AsmBytes[opc] and 8) <> 0;
    rexB := (AsmBytes[opc] and 1) <> 0;
    Inc(opc);
  end;
  if opc + 1 >= n then Exit;
  { xchg between registers: gas puts the FIRST (source) operand in ModRM.reg,
    and an exchange with the accumulator is 90+r (66 96 = xchg %ax,%si,
    49 91 = xchg %rax,%r9; never 90 itself). GRUB lnxboot.S `xchgl %ebp, %esi`.
    feature-gas-a-label-difference-across-a-frag-is-not-a-constant }
  if ((AsmBytes[opc] = $86) or (AsmBytes[opc] = $87)) and (n = opc + 2) and
     ((AsmBytes[opc + 1] and $C0) = $C0) then
  begin
    rr := (AsmBytes[opc + 1] shr 3) and 7;
    rb := AsmBytes[opc + 1] and 7;
    if rexPos >= 0 then
    begin
      if (AsmBytes[rexPos] and 4) <> 0 then rr := rr + 8;
      if (AsmBytes[rexPos] and 1) <> 0 then rb := rb + 8;
    end;
    { swap: the encoder put the destination in reg }
    k := rr; rr := rb; rb := k;
    { both the accumulator: 90, except `xchg %eax,%eax` in 64-bit code
      (87 c0, which zero-extends where 90 would not) }
    if (AsmBytes[opc] = $87) and ((rr = 0) or (rb = 0)) and
       (((rr = 0) and (rb = 0)) <= (GasCode32 or rexW or has66)) then
    begin
      if rr = 0 then k := rb else k := rr;
      AsmBytes[opc] := $90 or (k and 7);
      GasDelByte(n, opc + 1);
      if rexPos >= 0 then
      begin
        AsmBytes[rexPos] := (AsmBytes[rexPos] and $F8) or (k shr 3);
        if (AsmBytes[rexPos] = $40) or ((rr = 0) and (rb = 0)) then GasDelByte(n, rexPos);
      end;
      Exit;
    end;
    AsmBytes[opc + 1] := $C0 or ((rr and 7) shl 3) or (rb and 7);
    if rexPos >= 0 then
      AsmBytes[rexPos] := (AsmBytes[rexPos] and $FA) or ((rr shr 3) shl 2) or (rb shr 3);
    Exit;
  end;
  { 81 /r: the immediate is the last 2 (66) or 4 bytes }
  if AsmBytes[opc] = $81 then
  begin
    if code16 then begin if has66 then k := 4 else k := 2; end
    else if has66 and not rexW then k := 2 else k := 4;
    if (not code16) and GasImmConst and (n - k > opc + 1) then
    begin
      v := 0;
      for i := 0 to k - 1 do v := v or (Int64(AsmBytes[n - k + i]) shl (8 * i));
      if (k = 2) and (v >= $8000) then v := v - $10000;
      if (k = 4) and (v >= $80000000) then v := v - $100000000;
      if (v >= -128) and (v <= 127) then
      begin
        AsmBytes[opc] := $83;
        for i := 1 to k - 1 do GasDelByte(n, n - 1);
        Exit;
      end;
    end;
    if ((AsmBytes[opc + 1] and $C7) = $C0) and (not rexB) and (n = opc + 2 + k) then
    begin
      r := (AsmBytes[opc + 1] shr 3) and 7;
      AsmBytes[opc] := (r shl 3) or 5;
      GasDelByte(n, opc + 1);
    end;
    Exit;
  end;
  { push $imm: 68 iw/id -> 6A ib when a constant fits a signed byte }
  if (AsmBytes[opc] = $68) and GasImmConst then
  begin
    if code16 then begin if has66 then k := 4 else k := 2; end
    else if has66 then k := 2 else k := 4;
    if n = opc + 1 + k then
    begin
      v := 0;
      for i := 0 to k - 1 do v := v or (Int64(AsmBytes[n - k + i]) shl (8 * i));
      if (k = 2) and (v >= $8000) then v := v - $10000;
      if (k = 4) and (v >= $80000000) then v := v - $100000000;
      if (v >= -128) and (v <= 127) then
      begin
        AsmBytes[opc] := $6A;
        for i := 1 to k - 1 do GasDelByte(n, n - 1);
      end;
    end;
    Exit;
  end;
  { .code32: inc/dec %r32 (or %r16 with 66), FF /0 or /1 on a register ->
    40+r / 48+r; 64-bit code has no such form (they are REX there). GRUB
    lib/i386/setjmp.S `incl %eax`. }
  if GasCode32 and (not code16) and (AsmBytes[opc] = $FF) and (n = opc + 2) and
     ((AsmBytes[opc + 1] and $F0) = $C0) then
  begin
    AsmBytes[opc] := $40 or (AsmBytes[opc + 1] and $0F);
    GasDelByte(n, opc + 1);
    Exit;
  end;
  { 80 /r ib on al }
  if (AsmBytes[opc] = $80) and ((AsmBytes[opc + 1] and $C7) = $C0) and (not rexB) and (n = opc + 3) then
  begin
    r := (AsmBytes[opc + 1] shr 3) and 7;
    AsmBytes[opc] := (r shl 3) or 4;
    GasDelByte(n, opc + 1);
    Exit;
  end;
  { C0/C1 /r 1 -> D0/D1 /r }
  if (not code16) and ((AsmBytes[opc] = $C0) or (AsmBytes[opc] = $C1)) and GasImmConst and
     (AsmBytes[n - 1] = 1) then
  begin
    AsmBytes[opc] := AsmBytes[opc] + $10;
    GasDelByte(n, n - 1);
  end;
end;

{ .code32: an absolute address as gas writes it. The encoder's SIB no-base
  form (mod=00 rm=100 SIB=25) is right in both modes; in 32-bit code the
  shorter mod=00 rm=101 disp32 is absolute too (only 64-bit makes it
  rip-relative), and mov between eax/ax/al and an absolute address is the
  moffs form A0-A3. Rainyday's trampoline.S `movl OFF(x), %eax`: 7 bytes
  -> 5. bug-gas-code32-absolute-addresses-take-the-long-form }
procedure GasCode32Abs(var n: Integer);
var k, i, pos, opc, modrm: Integer; v: Int64;
begin
  for k := 0 to GasPhCount - 1 do
  begin
    if not GasPhMem[k] then Continue;
    if k = 0 then v := GAS_PH0 else v := GAS_PH1;
    pos := -1;
    for i := 2 to n - 4 do
      if (AsmBytes[i] = (v and $FF)) and (AsmBytes[i+1] = ((v shr 8) and $FF)) and
         (AsmBytes[i+2] = ((v shr 16) and $FF)) and (AsmBytes[i+3] = ((v shr 24) and $FF)) then
        pos := i;
    if (pos < 0) or (AsmBytes[pos - 1] <> $25) or ((AsmBytes[pos - 2] and $C7) <> $04) then Continue;
    modrm := (AsmBytes[pos - 2] and $38) or $05;
    AsmBytes[pos - 2] := modrm;
    GasDelByte(n, pos - 1);
    pos := pos - 1;
    opc := pos - 2;
    if (modrm = $05) and (opc >= 0) and (AsmBytes[opc] >= $88) and (AsmBytes[opc] <= $8B) and
       ((opc = 0) or (AsmBytes[opc - 1] in [$66, $26, $2E, $36, $3E, $64, $65])) then
    begin
      case AsmBytes[opc] of
        $8A: AsmBytes[opc] := $A0;
        $8B: AsmBytes[opc] := $A1;
        $88: AsmBytes[opc] := $A2;
        $89: AsmBytes[opc] := $A3;
      end;
      GasDelByte(n, opc + 1);
    end;
  end;
end;

{ .code16 from the .code32 encoding (GasTakeBytes has refused REX and 0x67).
  Both modes share every opcode; what differs is the DEFAULT size:
    - operand size: a 16-bit operation loses its 0x66 and a 32-bit one gains
      it, except mov to/from a control or debug register (0F 20-23) and mov
      to a segment register (8E), which have no operand size;
    - address size: an absolute address becomes 16-bit (ModRM rm=110,
      disp16, R_X86_64_16), with gas's moffs A0-A3 form for the accumulator;
      a 32-bit register in the address keeps the 32-bit form behind 0x67;
    - inc/dec of a register take gas's one-byte 40+r/48+r form.
  Prefixes go in gas's order: 67, then 66, then the opcode. The disp16 of
  each absolute operand is left at GasPh16Pos[k] for GasTakeBytes. }
var GasPh16Pos: array[0..1] of Integer;
    { the 16-bit r/m (0..7) of a .code16 address `disp(%bx,%si)` that rode
      the encoder as an absolute placeholder; -1 for a plain absolute.
      feature-gas-code16-16-bit-addressing }
    GasPh16Rm: array[0..1] of Integer;
procedure GasCode16Fix(const mn, ops, what: AnsiString; var n: Integer);
var pfx, opc, i, k, sz, pos, modrm: Integer; has66, add66, noSize: Boolean; v: Int64;
begin
  pfx := 0;
  while (pfx < n) and ((AsmBytes[pfx] = $66) or (AsmBytes[pfx] = $F0) or (AsmBytes[pfx] = $F2) or
        (AsmBytes[pfx] = $F3) or (AsmBytes[pfx] = $2E) or (AsmBytes[pfx] = $36) or
        (AsmBytes[pfx] = $3E) or (AsmBytes[pfx] = $26) or (AsmBytes[pfx] = $64) or
        (AsmBytes[pfx] = $65)) do Inc(pfx);
  if pfx >= n then GasError('.code16: internal: ' + what + ' encoded no opcode');
  sz := GasOpSize16(mn, ops);
  has66 := False;
  for i := 0 to pfx - 1 do if AsmBytes[i] = $66 then has66 := True;
  noSize := (AsmBytes[pfx] = $8E) or
            ((AsmBytes[pfx] = $0F) and (pfx + 1 < n) and (AsmBytes[pfx + 1] >= $20) and (AsmBytes[pfx + 1] <= $23));
  add66 := (sz = 4) and not has66 and not noSize;
  if (sz = 2) and has66 then
  begin
    i := 0;
    while AsmBytes[i] <> $66 do Inc(i);
    GasDelByte(n, i);
    Dec(pfx);
  end;
  opc := pfx;
  { inc/dec %r16/%r32: FF /0, FF /1 with a register -> 40+r, 48+r }
  if (AsmBytes[opc] = $FF) and (opc + 1 < n) and ((AsmBytes[opc + 1] and $F0) = $C0) and
     ((sz = 2) or (sz = 4)) then
  begin
    AsmBytes[opc] := $40 or (AsmBytes[opc + 1] and $0F);
    GasDelByte(n, opc + 1);
  end;
  { gas's short forms, which the encoder does not pick: 81 /r with an
    immediate that fits a signed byte becomes 83 /r ib, and a shift or rotate
    by 1 (C1 /r 01) becomes D1 /r. The immediate is the instruction's last
    field; a symbolic one (a placeholder) is never shortened. }
  if (AsmBytes[opc] = $81) and GasImmConst then
  begin
    if (sz = 2) or ((sz = 0) and has66) then k := 2 else k := 4;
    v := 0;
    for i := 0 to k - 1 do v := v or (Int64(AsmBytes[n - k + i]) shl (8 * i));
    if (k = 2) and (v >= $8000) then v := v - $10000;
    if (k = 4) and (v >= $80000000) then v := v - $100000000;
    if (v >= -128) and (v <= 127) then
    begin
      AsmBytes[opc] := $83;
      for i := 1 to k - 1 do GasDelByte(n, n - 1);
    end;
  end;
  if (AsmBytes[opc] = $C1) and (AsmBytes[n - 1] = 1) and GasImmConst then
  begin
    AsmBytes[opc] := $D1;
    GasDelByte(n, n - 1);
  end;
  for k := 0 to GasPhCount - 1 do
  begin
    GasPh16Pos[k] := -1;
    if not GasPhMem[k] then Continue;
    if k = 0 then v := GAS_PH0 else v := GAS_PH1;
    pos := -1;
    for i := 2 to n - 4 do
      if (AsmBytes[i] = (v and $FF)) and (AsmBytes[i+1] = ((v shr 8) and $FF)) and
         (AsmBytes[i+2] = ((v shr 16) and $FF)) and (AsmBytes[i+3] = ((v shr 24) and $FF)) then
        pos := i;
    if (pos < 0) or (AsmBytes[pos - 1] <> $25) or ((AsmBytes[pos - 2] and $C7) <> $04) then
      GasError('.code16: internal: ' + what + ': the absolute address did not encode as SIB disp32');
    modrm := (AsmBytes[pos - 2] and $38) or $06;
    AsmBytes[pos - 2] := modrm;
    GasDelByte(n, pos + 3);
    GasDelByte(n, pos + 2);
    GasDelByte(n, pos - 1);
    pos := pos - 1;
    AsmBytes[pos] := 0; AsmBytes[pos + 1] := 0;
    if GasPh16Rm[k] >= 0 then
    begin
      { mod 00 (no disp; [bp] has none, it is the absolute slot), 01 (disp8)
        or 10 (disp16, and any symbol) }
      modrm := (modrm and $38) or GasPh16Rm[k];
      if (GasPhP[k] < 0) and (GasPhM[k] < 0) then
      begin
        v := GasPhC[k];
        if (v >= 32768) and (v <= 65535) then v := v - 65536;
        if (v < -32768) or (v > 32767) then
          GasError('.code16: displacement ' + AInt64ToStr(GasPhC[k]) + ' does not fit in 16 bits: ' + what);
        if (v = 0) and (GasPh16Rm[k] <> 6) then
        begin
          GasDelByte(n, pos + 1);
          GasDelByte(n, pos);
        end
        else if (v >= -128) and (v <= 127) then
        begin
          modrm := modrm or $40;
          AsmBytes[pos] := Byte(v and $FF);
          GasDelByte(n, pos + 1);
        end
        else
        begin
          modrm := modrm or $80;
          AsmBytes[pos] := Byte(v and $FF);
          AsmBytes[pos + 1] := Byte((v shr 8) and $FF);
        end;
        AsmBytes[pos - 1] := modrm;
        GasPh16Pos[k] := -1;
        Continue;
      end;
      AsmBytes[pos - 1] := modrm or $80;
      GasPh16Pos[k] := pos;
      Continue;
    end;
    { mov between al/ax/eax and an absolute address: gas's moffs form }
    if (modrm = $06) and (pos - 2 = opc) and (AsmBytes[opc] >= $88) and (AsmBytes[opc] <= $8B) then
    begin
      case AsmBytes[opc] of
        $8A: AsmBytes[opc] := $A0;
        $8B: AsmBytes[opc] := $A1;
        $88: AsmBytes[opc] := $A2;
        $89: AsmBytes[opc] := $A3;
      end;
      GasDelByte(n, opc + 1);
      pos := pos - 1;
    end;
    GasPh16Pos[k] := pos;
  end;
  if add66 then
  begin
    GasInsByte(n, opc, $66);
    for k := 0 to GasPhCount - 1 do if GasPh16Pos[k] >= 0 then Inc(GasPh16Pos[k]);
  end;
  if GasNeed67 then
  begin
    GasInsByte(n, opc, $67);
    for k := 0 to GasPhCount - 1 do if GasPh16Pos[k] >= 0 then Inc(GasPh16Pos[k]);
  end;
end;

procedure GasLineStmt(const stmtIn: AnsiString); forward;

{ .if/.ifeq/.ifne/.ifdef/.ifndef/.else/.elseif/.endif: a stack of levels,
  each with whether it is assembling, whether a branch was taken, and
  whether its parent assembles. feature-gas-conditional-assembly }
var
  GasIfN: Integer;
  GasIfOn, GasIfTaken, GasIfParent: array[0..63] of Boolean;

{ The bytes AttEncodeOne left in AsmBytes become this section's, with their
  placeholders turned into fixups. }
procedure GasTakeBytes(const mn, ops: AnsiString);
var i, j, k, n, pfx, found, base, ripPos: Integer; v: Int64; insnEnd: Int64; kind: Integer;
    what: AnsiString;
begin
  what := mn + ' ' + ops;
  n := AsmBytesCount;
  { 32-bit addressing in 64-bit code: the reader put 0x67 first; gas puts a
    segment override before it (`movl %gs:4(%edi), %ecx` is 65 67 ...) }
  if (not GasCode32) and (n >= 2) and (AsmBytes[0] = $67) and
     (AsmBytes[1] in [$2E, $36, $3E, $26, $64, $65]) then
  begin
    AsmBytes[0] := AsmBytes[1];
    AsmBytes[1] := $67;
  end;
  if GasCode32 then
  begin
    pfx := 0;
    while (pfx < n) and ((AsmBytes[pfx] = $66) or (AsmBytes[pfx] = $F0) or (AsmBytes[pfx] = $F2) or
          (AsmBytes[pfx] = $F3) or (AsmBytes[pfx] = $2E) or (AsmBytes[pfx] = $36) or
          (AsmBytes[pfx] = $3E) or (AsmBytes[pfx] = $26) or (AsmBytes[pfx] = $64) or
          (AsmBytes[pfx] = $65)) do Inc(pfx);
    if (pfx < n) and (AsmBytes[pfx] = $67) then
      GasError('.code32: ' + what + ' encodes with an address-size prefix');
    if (pfx < n) and (AsmBytes[pfx] >= $40) and (AsmBytes[pfx] <= $4F) then
      GasError('.code32: ' + what + ' needs a REX prefix (a 64-bit operand or r8-r15),'
               + ' which 32-bit code cannot encode');
    if GasCode16 then GasCode16Fix(mn, ops, what, n);
    if not GasCode16 then GasCode32Abs(n);
  end;
  GasShortForms(n, GasCode16);
  { `sym(%rip)` was encoded as the absolute placeholder -- ModRM(mod=00,
    rm=100), SIB 0x25, disp32. Deleting the SIB byte and setting rm=101 makes
    the same instruction rip-relative, so every form that takes memory takes
    rip without the encoder knowing. }
  ripPos := -1;
  if GasHaveRip then
  begin
    v := GAS_PHR;
    for i := 2 to n - 4 do
      if (AsmBytes[i] = (v and $FF)) and (AsmBytes[i+1] = ((v shr 8) and $FF)) and
         (AsmBytes[i+2] = ((v shr 16) and $FF)) and (AsmBytes[i+3] = ((v shr 24) and $FF)) then
      begin
        if ripPos >= 0 then GasError(what + ': the rip operand appears twice in its encoding');
        ripPos := i;
      end;
    if (ripPos < 0) or (AsmBytes[ripPos - 1] <> $25) or ((AsmBytes[ripPos - 2] and $C7) <> $04) then
      GasError(what + ': internal: the rip operand did not encode as an absolute address');
    AsmBytes[ripPos - 2] := (AsmBytes[ripPos - 2] and $F8) or 5;
    for i := ripPos - 1 to n - 2 do AsmBytes[i] := AsmBytes[i + 1];
    Dec(n);
    Dec(ripPos);
    for j := 0 to 3 do AsmBytes[ripPos + j] := 0;
  end;
  base := Integer(GasCurOff);
  insnEnd := base + n;
  for k := 0 to GasPhCount - 1 do
  begin
    if GasCode16 and GasPhMem[k] then
    begin
      if GasPh16Pos[k] < 0 then Continue;   { a constant 16-bit address, written }
      GasAddFix(GasCur, base + GasPh16Pos[k], 2, GFK_ABS, GasPhC[k], GasPhP[k], GasPhM[k], insnEnd);
      Continue;
    end;
    if k = 0 then v := GAS_PH0 else v := GAS_PH1;
    found := -1;
    for i := 0 to n - 4 do
      if (AsmBytes[i] = (v and $FF)) and (AsmBytes[i+1] = ((v shr 8) and $FF)) and
         (AsmBytes[i+2] = ((v shr 16) and $FF)) and (AsmBytes[i+3] = ((v shr 24) and $FF)) then
      begin
        if found >= 0 then GasError(what + ': an operand''s address appears twice in its encoding');
        found := i;
      end;
    { A 16- or 8-bit IMMEDIATE (`movw $msg, %si` in GRUB's real-mode boot
      code, `movb $sym, %al`): the encoder kept the placeholder's low bytes
      in the instruction's last field. bug-gas-a-symbol-in-a-16-bit-immediate }
    if (found < 0) and not GasPhMem[k] and (n >= 3) and
       (AsmBytes[n - 2] = (v and $FF)) and (AsmBytes[n - 1] = ((v shr 8) and $FF)) then
    begin
      AsmBytes[n - 2] := 0; AsmBytes[n - 1] := 0;
      GasAddFix(GasCur, base + n - 2, 2, GFK_ABS, GasPhC[k], GasPhP[k], GasPhM[k], insnEnd);
      Continue;
    end;
    if (found < 0) and not GasPhMem[k] and (n >= 2) and (AsmBytes[n - 1] = (v and $FF)) then
    begin
      AsmBytes[n - 1] := 0;
      GasAddFix(GasCur, base + n - 1, 1, GFK_ABS, GasPhC[k], GasPhP[k], GasPhM[k], insnEnd);
      Continue;
    end;
    if found < 0 then
      GasError(what + ': an operand names a symbol, but its field is narrower than 32 bits');
    for j := 0 to 3 do AsmBytes[found + j] := 0;
    { 64-bit code: a displacement is sign-extended (R_X86_64_32S), and so is
      an imm32 under REX.W or in push; any other imm32 is a plain 32-bit
      value (R_X86_64_32), as gas has it: `movl $sym, %eax`, and Linux's
      `addl $pa_real_mode_base, %esp` in .code64 of an i386 object, where
      32S cannot be written }
    if GasCode32 then kind := GFK_ABS
    else if not GasPhImm[k] then kind := GFK_ABS32S
    else
    begin
      kind := GFK_ABS;
      j := 0;
      while (j < n) and ((AsmBytes[j] = $66) or (AsmBytes[j] = $67) or (AsmBytes[j] = $F0) or
                         (AsmBytes[j] = $F2) or (AsmBytes[j] = $F3) or (AsmBytes[j] = $2E) or
                         (AsmBytes[j] = $3E) or (AsmBytes[j] = $26) or (AsmBytes[j] = $36) or
                         (AsmBytes[j] = $64) or (AsmBytes[j] = $65)) do Inc(j);
      if (j < n) and ((AsmBytes[j] and $F8) = $48) then kind := GFK_ABS32S;
      if (j < n) and ((AsmBytes[j] and $F0) = $40) then Inc(j);
      if (j < n) and (AsmBytes[j] = $68) then kind := GFK_ABS32S;
    end;
    if GasPhGotOff[k] then kind := GFK_GOTOFF;
    { `addl $_GLOBAL_OFFSET_TABLE_, %ebx` after the pc thunk: gas makes the
      name PC-relative, R_386_GOTPC, with the field's offset from the
      instruction's start added (the thunk returned the instruction's
      address). Linux's 32-bit vDSO. feature-nodisx-linux-recipe }
    if GasElf32 and (GasPhP[k] >= 0) and (GasPhM[k] < 0) and
       (GasSymName[GasPhP[k]] = '_GLOBAL_OFFSET_TABLE_') then
    begin
      GasAddFix(GasCur, base + found, 4, GFK_GOTPC32, GasPhC[k] + found, GasPhP[k], GasPhM[k], insnEnd);
      Continue;
    end;
    GasAddFix(GasCur, base + found, 4, kind, GasPhC[k], GasPhP[k], GasPhM[k], insnEnd);
  end;
  if GasHaveRip then
  begin
    if GasRipGot then
      GasAddFix(GasCur, base + ripPos, 4, GFK_GOTPC, GasRipC, GasRipP, GasRipM, insnEnd)
    else
      GasAddFix(GasCur, base + ripPos, 4, GFK_PC, GasRipC, GasRipP, GasRipM, insnEnd);
    GasFixBr[GasFixCount - 1] := GAS_FIX_CALL;
  end;
  AttFixCount := 0;
  for i := 0 to n - 1 do GasEmitByte(AsmBytes[i]);
end;

{ Rewrite one operand: a symbolic part becomes a placeholder (or the rip
  label form), a constant one its decimal value. }
function GasRewriteOperand(const opIn: AnsiString): AnsiString; forward;

function GasRewriteOperandIn(const opIn: AnsiString): AnsiString;
var op, disp, spec, t: AnsiString; i, depth, open: Integer; c: Int64; p, m: Integer;
    rm16: Integer; u: AnsiString;
begin
  op := GasTrim(opIn);
  Result := op;
  if op = '' then Exit;
  if op[1] = '%' then
  begin
    { a segment override `%fs:disp(...)` keeps its prefix; the rest is memory }
    i := Pos(':', op);
    if i = 0 then Exit;
    Result := Copy(op, 1, i) + GasRewriteOperand(Copy(op, i + 1, Length(op) - i));
    Exit;
  end;
  if op[1] = '$' then
  begin
    GasEval(Copy(op, 2, Length(op) - 1), c, p, m);
    { AInt64ToStr, not AIntToStr: the value is an Int64, and the 32-bit
      formatter turned `mov $0x0101010101010101,%r9` into `mov $0x01010101`
      and `mov $0x80000000,%rax` into a sign-extended -2^31, both silently.
      NetBSD's memset.S. bug-gas-a-64-bit-immediate-was-truncated-to-32-bits }
    if (p < 0) and (m < 0) then begin Result := '$' + AInt64ToStr(c); Exit; end;
    if GasPhCount >= 2 then GasError('more than two symbolic operands in one instruction');
    GasPhC[GasPhCount] := c; GasPhP[GasPhCount] := p; GasPhM[GasPhCount] := m;
    GasPhMem[GasPhCount] := False;
    GasPhGotOff[GasPhCount] := False;
    GasPhImm[GasPhCount] := True;
    GasPh16Rm[GasPhCount] := -1;
    if GasPhCount = 0 then Result := '$' + AIntToStr(GAS_PH0) else Result := '$' + AIntToStr(GAS_PH1);
    Inc(GasPhCount);
    Exit;
  end;
  { memory: [disp] [( base-spec )] -- the LAST top-level ( ) is a base spec
    only when it starts with a register or a comma }
  spec := '';
  disp := op;
  if op[Length(op)] = ')' then
  begin
    depth := 0; open := 0;
    for i := Length(op) downto 1 do
    begin
      if op[i] = ')' then Inc(depth)
      else if op[i] = '(' then
      begin
        Dec(depth);
        if depth = 0 then begin open := i; Break; end;
      end;
    end;
    if open > 0 then
    begin
      spec := GasTrim(Copy(op, open + 1, Length(op) - open - 1));
      if (spec <> '') and ((spec[1] = '%') or (spec[1] = ',')) then
        disp := GasTrim(Copy(op, 1, open - 1))
      else
        spec := '';
    end;
  end;
  if spec <> '' then spec := '(' + spec + ')';
  if CaseEqual(spec, '(%rip)') then
  begin
    if GasCode32 then GasError('.code32 has no rip-relative addressing: ' + op);
    if GasHaveRip then GasError('two rip-relative operands in one instruction');
    GasRipGot := False;
    if disp = '' then begin GasRipC := 0; GasRipP := -1; GasRipM := -1; end
    else
    begin
      GasExReloc := 0; GasExGotOk := True;
      GasEval(disp, GasRipC, GasRipP, GasRipM);
      GasExGotOk := False;
      GasRipGot := GasExReloc = 2;
      if GasRipGot and ((GasRipP < 0) or (GasRipM >= 0)) then
        GasError('@GOTPCREL needs a symbol: ' + op);
    end;
    GasHaveRip := True;
    Result := AIntToStr(GAS_PHR);
    Exit;
  end;
  { .code16: a register in the address makes it a 32-bit address (gas puts
    0x67 in front); the 16-bit forms (%bx), (%bp,%si), ... have no encoder. }
  rm16 := -1;
  if GasCode16 and (spec <> '') then
  begin
    t := GasLower(spec);
    u := '';
    for i := 1 to Length(t) do if (t[i] <> ' ') and (t[i] <> #9) then u := u + t[i];
    t := u;
    if t = '(%bx,%si)' then rm16 := 0
    else if (t = '(%bx,%di)') then rm16 := 1
    else if (t = '(%bp,%si)') then rm16 := 2
    else if (t = '(%bp,%di)') then rm16 := 3
    else if (t = '(%si)') then rm16 := 4
    else if (t = '(%di)') then rm16 := 5
    else if (t = '(%bp)') then rm16 := 6
    else if (t = '(%bx)') then rm16 := 7
    else if (Pos('%bx', t) > 0) or (Pos('%bp', t) > 0) or (Pos('%si', t) > 0) or (Pos('%di', t) > 0) then
      GasError('.code16: 16-bit addressing ' + op + ' takes only bx or bp as base and si or di'
               + ' as index, unscaled');
    if rm16 >= 0 then
    begin
      { an absolute placeholder for the encoder; GasCode16Fix writes the
        real ModRM. Always a placeholder, so a constant disp is found too. }
      if disp = '' then begin c := 0; p := -1; m := -1; end
      else GasEval(disp, c, p, m);
      if GasPhCount >= 2 then GasError('more than two symbolic operands in one instruction');
      GasPhC[GasPhCount] := c; GasPhP[GasPhCount] := p; GasPhM[GasPhCount] := m;
      GasPhMem[GasPhCount] := True;
      GasPhGotOff[GasPhCount] := False;
      GasPhImm[GasPhCount] := False;
      GasPh16Rm[GasPhCount] := rm16;
      if GasPhCount = 0 then Result := AIntToStr(GAS_PH0) else Result := AIntToStr(GAS_PH1);
      Inc(GasPhCount);
      Exit;
    end;
    GasNeed67 := True;
  end;
  if disp = '' then begin Result := spec; Exit; end;
  GasExReloc := 0; GasExGotOffOk := True;
  GasEval(disp, c, p, m);
  GasExGotOffOk := False;
  if (GasExReloc = 3) and ((p < 0) or (m >= 0)) then GasError('@GOTOFF needs a symbol: ' + op);
  if (p < 0) and (m < 0) and not (GasCode32 and (spec = '')) then
  begin
    { a displacement is a disp32: say so instead of truncating it }
    if (c < -2147483648) or (c > 4294967295) then
      GasError('displacement ' + AInt64ToStr(c) + ' does not fit in 32 bits: ' + op);
    Result := AInt64ToStr(c) + spec;
    Exit;
  end;
  if GasPhCount >= 2 then GasError('more than two symbolic operands in one instruction');
  GasPhC[GasPhCount] := c; GasPhP[GasPhCount] := p; GasPhM[GasPhCount] := m;
  GasPhMem[GasPhCount] := spec = '';
  GasPhGotOff[GasPhCount] := GasExReloc = 3;
  GasPhImm[GasPhCount] := False;
  GasPh16Rm[GasPhCount] := -1;
  if GasPhCount = 0 then Result := AIntToStr(GAS_PH0) + spec else Result := AIntToStr(GAS_PH1) + spec;
  Inc(GasPhCount);
end;

{ an instruction operand: a label difference folds only within one frag }
function GasRewriteOperand(const opIn: AnsiString): AnsiString;
var save: Boolean;
begin
  save := GasEvalSizing;
  GasEvalSizing := True;
  Result := GasRewriteOperandIn(opIn);
  GasEvalSizing := save;
end;

{ `.code32` moves to and from a control register name a 32-bit register;
  the encoder (rightly, for 64-bit code) wants the 64-bit name. 0F 20/22 have
  no REX.W either way, so for r0..r7 the bytes are the same: rename. }
function GasCode32CrOperand(const op: AnsiString): AnsiString;
var t: AnsiString;
begin
  t := GasLower(GasTrim(op));
  Result := op;
  if (Length(t) = 4) and (t[1] = '%') and (t[2] = 'e') then
    Result := '%r' + Copy(t, 3, 2);
end;

procedure GasEncodeGeneric(const mnIn, ops: AnsiString);
var text, mn, o: AnsiString; k, n: Integer; hasCr: Boolean;
begin
  GasPhCount := 0;
  GasHaveRip := False;
  GasNeed67 := False;
  mn := mnIn;
  n := GasSplitCount(ops);
  hasCr := False;
  if GasCode32 then
    for k := 0 to n - 1 do
      if GasStartsWith(GasLower(GasSplitItem(ops, k)), '%cr') then hasCr := True;
  if hasCr and ((GasLower(mn) = 'movl') or (GasLower(mn) = 'mov')) then mn := 'mov';
  text := mn;
  for k := 0 to n - 1 do
  begin
    if k = 0 then text := text + ' ' else text := text + ', ';
    o := GasSplitItem(ops, k);
    if hasCr then o := GasCode32CrOperand(o);
    { `inl (%dx), %eax`: gas takes the port register in parentheses too
      (Linux's vmware.c hypercalls). feature-nodisx-linux-recipe }
    if (GasLower(GasTrim(o)) = '(%dx)') and
       (GasStartsWith(GasLower(mn), 'in') or GasStartsWith(GasLower(mn), 'out')) then o := '%dx';
    text := text + GasRewriteOperand(o);
  end;
  CurTok.Line := GasLineNo;   { errors raised inside the AT&T reader name this line }
  AttSrc := text;
  AttPos := 1;
  AttExtended := False;
  AttMaxOpnd := -1;
  AttInstrOrd := 0;
  AttLblCount := 0;
  AttFixCount := 0;
  AsmRipFixPos := -1;
  AsmBytesCount := 0;
  AttGasMode := True;
  AttGasCode32 := GasCode32;
  AttEncodeOne;
  AttGasMode := False;
  AttGasCode32 := False;
  GasTakeBytes(mn, ops);
end;

function GasRegNum64(const r: AnsiString; var num: Integer): Boolean;
var size: Integer; nm: AnsiString;
begin
  Result := False;
  nm := GasTrim(r);
  if (Length(nm) < 2) or (nm[1] <> '%') then Exit;
  nm := Copy(nm, 2, Length(nm) - 1);
  if not AsmRegNum(nm, num, size) then Exit;
  Result := size = 8;
end;

{ a 32-bit general register, for .code32's indirect branches }
function GasRegNum32(const r: AnsiString; var num: Integer): Boolean;
var size: Integer; nm: AnsiString;
begin
  Result := False;
  nm := GasTrim(r);
  if (Length(nm) < 2) or (nm[1] <> '%') then Exit;
  nm := Copy(nm, 2, Length(nm) - 1);
  if not AsmRegNum(nm, num, size) then Exit;
  Result := (size = 4) and (num < 8);
end;

function GasJccCode(const mn: AnsiString): Integer;
begin
  Result := -1;
  if (Length(mn) >= 2) and (mn[1] = 'j') then
    Result := AsmCC(Copy(mn, 2, Length(mn) - 1));
end;

{ A branch target: an expression, or `*operand` for an indirect one. }
procedure GasBrEnsure(n: Integer);
var k, old: Integer;
begin
  if n < Length(GasBrLong) then Exit;
  old := Length(GasBrLong);
  SetLength(GasBrLong, n + 64);
  for k := old to n + 63 do GasBrLong[k] := False;
end;

procedure GasBranch(const mn, ops: AnsiString);
var op, a: AnsiString; k: Integer; c: Int64; p, m, r, cc, kind: Integer; pos0: Int64; isCall, isJmp, relaxed: Boolean;
begin
  relaxed := False;
  op := GasTrim(ops);
  if GasSplitCount(op) <> 1 then GasError(mn + ' takes one operand');
  isCall := (mn = 'call') or (mn = 'callq') or (mn = 'calll');
  isJmp := (mn = 'jmp') or (mn = 'jmpq') or (mn = 'jmpl');
  if (op <> '') and (op[1] = '*') then
  begin
    if not (isCall or isJmp) then GasError(mn + ' cannot be indirect');
    op := GasTrim(Copy(op, 2, Length(op) - 1));
    { .code32 (GRUB's startup.S `jmp *%esi`): FF /2 or /4 on r/m32 -- the
      64-bit bytes without REX for a register, and push's FF /6 re-fielded for
      memory as below. .code16 would need 66 and stays refused.
      bug-gas-an-indirect-branch-in-code32 }
    { .code16 through a register: FF /2 or /4, 0x66 for a 32-bit one
      (GRUB's startup.S `calll *%eax`); memory stays refused. }
    if GasCode16 then
    begin
      a := GasTrim(op);
      if (Length(a) >= 3) and (a[1] = '%') and AsmRegNum(Copy(a, 2, Length(a) - 1), r, k) and
         ((k = 2) or (k = 4)) and (r < 8) then
      begin
        if k = 4 then GasEmitByte($66);
        GasEmitByte($FF);
        if isCall then GasEmitByte($D0 or r) else GasEmitByte($E0 or r);
        Exit;
      end;
      { memory: pushw's (pushl's, for calll/jmpl) FF /6 re-fielded, as the
        32/64-bit form below. GRUB's boot.S `jmp *(kernel_address)`. }
      pos0 := GasCurOff;
      if (mn = 'calll') or (mn = 'jmpl') then GasEncodeGeneric('pushl', op) else GasEncodeGeneric('pushw', op);
      p := pos0;
      while (p < GasCurOff) and (Ord(GasSecData[GasCur][p + 1]) in [$26, $2E, $36, $3E, $64, $65, $66, $67]) do Inc(p);
      if (p + 1 >= GasCurOff) or (Ord(GasSecData[GasCur][p + 1]) <> $FF) then
        GasError('.code16: an indirect ' + mn + ' through memory: unexpected encoding');
      m := Ord(GasSecData[GasCur][p + 2]) and $C7;
      if isCall then m := m or (2 shl 3) else m := m or (4 shl 3);
      GasSecData[GasCur][p + 2] := Chr(m);
      Exit;
    end;
    if GasCode32 and GasRegNum32(op, r) then
    begin
      GasEmitByte($FF);
      if isCall then GasEmitByte($D0 or r) else GasEmitByte($E0 or r);
      Exit;
    end;
    if GasCode32 and (op <> '') and (op[1] = '%') then
      GasError('.code32: an indirect ' + mn + ' takes a 32-bit register or memory');
    if not GasRegNum64(op, r) then
    begin
      { call/jmp *mem are FF /2 and FF /4 on r/m64: byte for byte push's
        FF /6 (no REX.W, 64-bit by default) except the ModRM reg field. The
        shared encoder writes the push; only that field changes, so lengths
        and any rip fixup stay right. libffi's x86/win64.S:
        `call *16(%rbp)`. feature-gas-what-libffi-x86-assembly-needs }
      pos0 := GasCurOff;
      if GasCode32 then GasEncodeGeneric('pushl', op) else GasEncodeGeneric('pushq', op);
      p := pos0;
      while (p < GasCurOff) and (Ord(GasSecData[GasCur][p + 1]) >= $40) and (Ord(GasSecData[GasCur][p + 1]) <= $4F) do Inc(p);
      if (p + 1 >= GasCurOff) or (Ord(GasSecData[GasCur][p + 1]) <> $FF) then
        GasError('an indirect ' + mn + ' through memory: unexpected encoding');
      m := Ord(GasSecData[GasCur][p + 2]) and $C7;
      if isCall then m := m or (2 shl 3) else m := m or (4 shl 3);
      GasSecData[GasCur][p + 2] := Chr(m);
      Exit;
    end;
    if r >= 8 then GasEmitByte($41);
    GasEmitByte($FF);
    if isCall then GasEmitByte($D0 or (r and 7)) else GasEmitByte($E0 or (r and 7));
    Exit;
  end;
  GasExReloc := 0; GasExPltOk := True;
  GasEval(op, c, p, m);
  GasExPltOk := False;
  if m >= 0 then GasError(mn + ' to a difference of symbols');
  if p < 0 then GasError(mn + ' to an absolute address');
  if (mn = 'loop') or (mn = 'loopl') or (mn = 'loopq') or (mn = 'loope') or (mn = 'loopz') or
     (mn = 'loopne') or (mn = 'loopnz') or (mn = 'jecxz') or (mn = 'jrcxz') or (mn = 'jcxz') then
  begin
    { the counter is cx, ecx or rcx by the ADDRESS size: 0x67 picks the
      other one (ecx in 16- and 64-bit code, cx in 32-bit code) }
    if GasCode16 and ((mn = 'loopl') or (mn = 'jecxz')) then GasEmitByte($67);
    if (mn = 'jcxz') and not GasCode16 then
    begin
      if not GasCode32 then GasError('64-bit code has no jcxz');
      GasEmitByte($67);
    end;
    if (mn = 'loopq') and GasCode32 then GasError('only 64-bit code has loopq');
    if (mn = 'loop') or (mn = 'loopl') or (mn = 'loopq') then GasEmitByte($E2)
    else if (mn = 'loope') or (mn = 'loopz') then GasEmitByte($E1)
    else if (mn = 'loopne') or (mn = 'loopnz') then GasEmitByte($E0)
    else
    begin
      if (mn = 'jecxz') and not GasCode32 then GasEmitByte($67);
      if (mn = 'jrcxz') and GasCode32 then GasError('.code32 has no jrcxz');
      GasEmitByte($E3);
    end;
    pos0 := GasCurOff;
    GasEmitByte(0);
    GasAddFix(GasCur, pos0, 1, GFK_PC8, c, p, m, pos0 + 1);
    Exit;
  end;
  kind := GFK_PLT;
  { PLT32 is 64-bit code's: a branch in .code32 of an x86-64 object is
    R_X86_64_PC32, as gas writes it (Linux's compressed/head_64.S) }
  if GasCode32 then kind := GFK_PC;
  { .code16 relaxes too, as gas does (GRUB's boot.S is 512 bytes and its
    first `jmp` must be the 2-byte EB); `jmpl` asks for rel32 by name. }
  if not isCall and not (GasCode16 and (mn = 'jmpl')) then
  begin
    cc := -1;
    if not isJmp then
    begin
      cc := GasJccCode(mn);
      if cc < 0 then GasError('unknown branch ' + mn);
    end;
    r := GasBrN;
    Inc(GasBrN);
    GasBrEnsure(r);
    if not GasBrLong[r] then
    begin
      if isJmp then GasEmitByte($EB) else GasEmitByte($70 or cc);
      pos0 := GasCurOff;
      GasEmitByte(0);
      GasAddFix(GasCur, pos0, 1, GFK_PC8, c, p, m, pos0 + 1);
      GasFixBr[GasFixCount - 1] := r;
      Inc(GasSecFrag[GasCur]);
      Exit;
    end;
    relaxed := True;
  end;
  { .code16: E8/E9/0F 8x take a rel16; `calll`/`jmpl` keep rel32 behind 0x66 }
  if GasCode16 and ((mn = 'calll') or (mn = 'jmpl')) then GasEmitByte($66);
  if isCall then GasEmitByte($E8)
  else if isJmp then GasEmitByte($E9)
  else
  begin
    cc := GasJccCode(mn);
    if cc < 0 then GasError('unknown branch ' + mn);
    GasEmitByte($0F);
    GasEmitByte($80 or cc);
  end;
  pos0 := GasCurOff;
  if GasCode16 and (mn <> 'calll') and (mn <> 'jmpl') then
  begin
    GasEmitLE(0, 2);
    GasAddFix(GasCur, pos0, 2, kind, c, p, m, pos0 + 2);
    if isCall then GasFixBr[GasFixCount - 1] := GAS_FIX_CALL;
    Exit;
  end;
  GasEmitLE(0, 4);
  GasAddFix(GasCur, pos0, 4, kind, c, p, m, pos0 + 4);
  if isCall then GasFixBr[GasFixCount - 1] := GAS_FIX_CALL;
  if relaxed then Inc(GasSecFrag[GasCur]);
end;

{ Instructions with no operands, by their bytes. asmenc knows a codegen-shaped
  subset; a kernel needs the rest, and a table is the honest form for them.
  A 48-prefixed one does not exist in 32-bit code. }
function GasNoSpace(const t: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(t) do
    if (t[i] <> ' ') and (t[i] <> #9) then Result := Result + t[i];
end;

function GasZeroOp(const mn: AnsiString): Boolean;
var b: AnsiString; i: Integer;
begin
  b := '';
  if mn = 'cld' then b := #$FC else if mn = 'std' then b := #$FD
  else if mn = 'cli' then b := #$FA else if mn = 'sti' then b := #$FB
  else if mn = 'hlt' then b := #$F4 else if mn = 'nop' then b := #$90
  else if mn = 'pause' then b := #$F3#$90 else if mn = 'int3' then b := #$CC
  else if mn = 'clc' then b := #$F8 else if mn = 'stc' then b := #$F9 else if mn = 'cmc' then b := #$F5
  else if mn = 'leave' then b := #$C9 else if (mn = 'leaveq') or (mn = 'leavel') then b := #$C9
  else if mn = 'rdmsr' then b := #$0F#$32 else if mn = 'wrmsr' then b := #$0F#$30
  else if mn = 'rdtsc' then b := #$0F#$31 else if mn = 'rdtscp' then b := #$0F#$01#$F9
  else if mn = 'cpuid' then b := #$0F#$A2 else if mn = 'ud2' then b := #$0F#$0B
  else if mn = 'clts' then b := #$0F#$06 else if mn = 'wbinvd' then b := #$0F#$09
  else if mn = 'invd' then b := #$0F#$08
  else if mn = 'lfence' then b := #$0F#$AE#$E8 else if mn = 'mfence' then b := #$0F#$AE#$F0
  else if mn = 'sfence' then b := #$0F#$AE#$F8
  else if mn = 'swapgs' then b := #$0F#$01#$F8 else if mn = 'syscall' then b := #$0F#$05
  else if mn = 'stac' then b := #$0F#$01#$CB else if mn = 'clac' then b := #$0F#$01#$CA   { SMAP }
  else if (mn = 'sysretq') then b := #$48#$0F#$07 else if (mn = 'sysretl') or (mn = 'sysret') then b := #$0F#$07
  else if (mn = 'sysexit') then b := #$0F#$35 else if (mn = 'sysenter') then b := #$0F#$34
  else if (mn = 'pushfq') or ((mn = 'pushf') and not GasCode32) then b := #$9C
  else if (mn = 'popfq') or ((mn = 'popf') and not GasCode32) then b := #$9D
  else if (mn = 'pushfl') or ((mn = 'pushf') and GasCode32) then b := #$9C
  else if (mn = 'popfl') or ((mn = 'popf') and GasCode32) then b := #$9D
  else if (mn = 'cltq') or (mn = 'cdqe') then b := #$48#$98 else if (mn = 'cqto') or (mn = 'cqo') then b := #$48#$99
  else if (mn = 'cltd') or (mn = 'cdq') then b := #$99 else if (mn = 'cwtl') or (mn = 'cwde') then b := #$98
  else if mn = 'xgetbv' then b := #$0F#$01#$D0 else if mn = 'xsetbv' then b := #$0F#$01#$D1 else if mn = 'fninit' then b := #$DB#$E3
  else if mn = 'movsb' then b := #$A4 else if mn = 'movsq' then b := #$48#$A5 else if mn = 'movsl' then b := #$A5
  else if mn = 'stosb' then b := #$AA else if mn = 'stosq' then b := #$48#$AB else if mn = 'stosl' then b := #$AB
  else if mn = 'lodsb' then b := #$AC else if mn = 'lodsq' then b := #$48#$AD
  else if mn = 'cmpsb' then b := #$A6 else if mn = 'scasb' then b := #$AE
  { Linux 6.18's x86 headers: port string I/O (outsb/insb...), AMD's
    monitorx/mwaitx, and a segment prefix alone on its line (nospec-branch.h
    `ds` before an indirect call). feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  else if mn = 'emms' then b := #$0F#$77   { Linux's fpu/core.c, after MMX }
  else if mn = 'endbr64' then b := #$F3#$0F#$1E#$FA else if mn = 'endbr32' then b := #$F3#$0F#$1E#$FB
  else if mn = 'outsb' then b := #$6E else if mn = 'outsl' then b := #$6F
  else if mn = 'insb' then b := #$6C else if mn = 'insl' then b := #$6D
  else if mn = 'monitor' then b := #$0F#$01#$C8 else if mn = 'mwait' then b := #$0F#$01#$C9
  else if mn = 'monitorx' then b := #$0F#$01#$FA else if mn = 'mwaitx' then b := #$0F#$01#$FB
  else if mn = 'serialize' then b := #$0F#$01#$E8 else if mn = 'wbnoinvd' then b := #$F3#$0F#$09
  else if mn = 'rdpkru' then b := #$0F#$01#$EE else if mn = 'wrpkru' then b := #$0F#$01#$EF
  else if mn = 'vmcall' then b := #$0F#$01#$C1 else if mn = 'vmmcall' then b := #$0F#$01#$D9
  else if mn = 'cs' then b := #$2E else if mn = 'ds' then b := #$3E
  else if mn = 'es' then b := #$26 else if mn = 'ss' then b := #$36
  else if mn = 'fs' then b := #$64 else if mn = 'gs' then b := #$65;
  { the 16-bit spellings: the default under .code16, 0x66 elsewhere }
  if b = '' then
  begin
    if mn = 'movsw' then b := #$A5 else if mn = 'stosw' then b := #$AB
    else if mn = 'lodsw' then b := #$AD else if mn = 'lodsl' then b := #$AD
    else if mn = 'outsw' then b := #$6F else if mn = 'insw' then b := #$6D
    else if (mn = 'cbtw') or (mn = 'cbw') then b := #$98 else if (mn = 'cwtd') or (mn = 'cwd') then b := #$99
    else if mn = 'pushfw' then b := #$9C else if mn = 'popfw' then b := #$9D;
    if (b <> '') and (not GasCode16) and (mn <> 'lodsl') then b := #$66 + b;
  end
  else if GasCode16 and ((mn = 'pushfl') or (mn = 'popfl') or (mn = 'movsl') or (mn = 'stosl') or
          (mn = 'cltd') or (mn = 'cdq') or (mn = 'cwtl') or (mn = 'cwde') or (mn = 'leavel')) then
    b := #$66 + b;
  if GasCode16 and (mn = 'lodsl') then b := #$66 + b;
  Result := b <> '';
  if not Result then Exit;
  if GasCode32 and (b[1] = #$48) then GasError('.code32 has no ' + mn);
  if (not GasCode32) and ((mn = 'pushfl') or (mn = 'popfl')) then GasError('64-bit code has no ' + mn);
  for i := 1 to Length(b) do GasEmitByte(Ord(b[i]));
end;

function GasAlFind(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to GasAlN - 1 do
    if GasAlName[i] = nm then begin Result := i; Exit; end;
end;

{ an operand string with each register alias by its register }
function GasAlApply(const ops: AnsiString): AnsiString;
var i, st, k: Integer; w: AnsiString;
begin
  Result := '';
  i := 1;
  while i <= Length(ops) do
  begin
    if GasIsIdStart(ops[i]) and ((i = 1) or not (GasIsIdChar(ops[i - 1]) or (ops[i - 1] = '%') or (ops[i - 1] = '.'))) then
    begin
      st := i;
      while (i <= Length(ops)) and GasIsIdChar(ops[i]) do Inc(i);
      w := Copy(ops, st, i - st);
      k := GasAlFind(w);
      if k >= 0 then Result := Result + GasAlReg[k] else Result := Result + w;
    end
    else
    begin
      Result := Result + ops[i];
      Inc(i);
    end;
  end;
end;

procedure GasInstr(const mnIn, opsIn: AnsiString);
var mn, ops, a0, a1: AnsiString; r, k, pos0Int: Integer; sel, pos0: Int64;
begin
  GasInData := False;
  mn := GasLower(mnIn);
  ops := GasTrim(opsIn);
  if GasCode16Gcc then
  begin
    if (mn = 'call') or (mn = 'ret') or (mn = 'leave') or (mn = 'enter') or (mn = 'pushf') or
       (mn = 'popf') or (mn = 'iret') or (mn = 'lcall') then mn := mn + 'l'
    else if ((mn = 'push') or (mn = 'pop')) and (ops <> '') and (ops[1] <> '%') then mn := mn + 'l';
  end;
  { `inb $0x92` / `outb $0x92`: gas lets the accumulator go unwritten when
    the size suffix names it (GRUB's relocator16.S). Spelled out here, the
    two-operand form the instruction reader knows.
    bug-gas-indirect-ljmp-and-a-scale-with-no-index }
  if (ops <> '') and (GasSplitCount(ops) = 1) and
     ((mn = 'inb') or (mn = 'inw') or (mn = 'inl') or (mn = 'outb') or (mn = 'outw') or (mn = 'outl')) then
  begin
    case mn[Length(mn)] of
      'b': a0 := '%al';
      'w': a0 := '%ax';
    else a0 := '%eax';
    end;
    if mn[1] = 'i' then ops := ops + ', ' + a0 else ops := a0 + ', ' + ops;
  end;
  { an instruction outside a code section is assembled as gas does: Linux
    keeps la57toggle.S's trampoline in .rodata, copied before it runs }
  { prefixes written as their own word }
  if (mn = 'lock') or (mn = 'rep') or (mn = 'repe') or (mn = 'repz') or
     (mn = 'repne') or (mn = 'repnz') or
     { a segment override as a word: `ds call *%rax` (nospec-branch.h) }
     (mn = 'cs') or (mn = 'ds') or (mn = 'es') or (mn = 'ss') or (mn = 'fs') or (mn = 'gs') or
     { CET's `notrack jmp *%rcx`, gcc's switch jump under -fcf-protection:
       the ds byte (Linux's compressed/misc.c) }
     (mn = 'notrack') then
  begin
    if mn = 'cs' then GasEmitByte($2E)
    else if (mn = 'ds') or (mn = 'notrack') then GasEmitByte($3E)
    else if mn = 'es' then GasEmitByte($26)
    else if mn = 'ss' then GasEmitByte($36)
    else if mn = 'fs' then GasEmitByte($64)
    else if mn = 'gs' then GasEmitByte($65)
    else if mn = 'lock' then GasEmitByte($F0)
    else if (mn = 'repne') or (mn = 'repnz') then GasEmitByte($F2)
    else GasEmitByte($F3);
    pos0 := GasCurOff - 1;
    if ops <> '' then GasLineStmt(ops);   { the prefixed instruction }
    { gas writes the prefixes in its own order: segment, 67, 66 before lock
      and rep (`rep stosl` in .code16 is 66 F3 AB, Linux's video.c) }
    if (Ord(GasSecData[GasCur][pos0 + 1]) in [$F0, $F2, $F3]) then
    begin
      { r: the prefix's character (offset + 1) }
      r := Integer(pos0) + 1;
      while (r < GasCurOff) and (Ord(GasSecData[GasCur][r + 1]) in [$26, $2E, $36, $3E, $64, $65, $66, $67]) do
      begin
        a0 := GasSecData[GasCur][r];
        GasSecData[GasCur][r] := GasSecData[GasCur][r + 1];
        GasSecData[GasCur][r + 1] := a0[1];
        Inc(r);
      end;
    end;
    Exit;
  end;
  if (mn = 'jmp') or (mn = 'jmpq') or (mn = 'jmpl') or (mn = 'call') or (mn = 'callq') or
     (mn = 'calll') or (GasJccCode(mn) >= 0) or (mn = 'loop') or (mn = 'loopl') or
     (mn = 'loopq') or (mn = 'loope') or (mn = 'loopz') or (mn = 'loopne') or
     (mn = 'loopnz') or (mn = 'jecxz') or (mn = 'jrcxz') or (mn = 'jcxz') then
  begin
    GasBranch(mn, ops);
    Exit;
  end;
  { ljmp/lcall $sel, $off: EA/9A ptr16:16 or ptr16:32 by the operand size.
    Plain ljmp is the mode's default (16-bit under .code16, gas's ljmpw);
    the l/w suffix picks one, with 0x66 when it is not the default. }
  { The INDIRECT far jump and call through memory, `ljmp *mem` / `lcall
    *mem`: FF /5 and FF /3 on an m16:32 far pointer (no REX.W, as gas), in
    32- and 64-bit code. Encoded as push's FF /6 with the ModRM reg field
    changed, like GasBranch's near forms. GRUB's relocator_common.S
    (RELOAD_GDT). bug-gas-indirect-ljmp-and-a-scale-with-no-index }
  if ((mn = 'ljmp') or (mn = 'lcall') or (mn = 'ljmpl') or (mn = 'lcalll') or (mn = 'ljmpw') or (mn = 'lcallw')) and
     (GasTrim(ops) <> '') and (GasTrim(ops)[1] = '*') then
  begin
    { the size says the pointer: ljmpw/lcallw an m16:16 one (Linux's
      arch/x86/boot/pm.c `lcallw *boot_params+520`), ljmpl/lcalll m16:32,
      a 66 prefix where it is not the code's own size }
    if (mn = 'ljmpw') or (mn = 'lcallw') then pos0Int := 2
    else if (mn = 'ljmpl') or (mn = 'lcalll') then pos0Int := 4
    else pos0Int := 0;
    { ljmpl/lcalll: the same m16:32 pointer, spelled with its size (Linux's
      reboot.c `ljmpl *24(%rax)`, trampoline_64.S `ljmpl *tr_compat(%rip)`) }
    if (mn = 'ljmpl') or (mn = 'ljmpw') then mn := 'ljmp' else if (mn = 'lcalll') or (mn = 'lcallw') then mn := 'lcall';
    { .code16 too: an m16:16 pointer, `lcall *%cs:off` in GRUB's
      drivemap_int13h.S, from pushw's FF /6. }
    a0 := GasTrim(Copy(GasTrim(ops), 2, Length(GasTrim(ops)) - 1));
    if GasRegNum64(a0, r) then GasError(mn + ' *%reg is not a far pointer: it needs memory');
    pos0 := GasCurOff;
    if (pos0Int = 2) and not GasCode16 then GasEmitByte($66);
    if GasCode16 and (pos0Int <> 4) then GasEncodeGeneric('pushw', a0)
    else if GasCode32 then GasEncodeGeneric('pushl', a0) else GasEncodeGeneric('pushq', a0);
    r := pos0;
    while (r < GasCurOff) and (((Ord(GasSecData[GasCur][r + 1]) >= $40) and (Ord(GasSecData[GasCur][r + 1]) <= $4F)) or
          (Ord(GasSecData[GasCur][r + 1]) in [$26, $2E, $36, $3E, $64, $65, $66, $67])) do Inc(r);
    if (r + 1 >= GasCurOff) or (Ord(GasSecData[GasCur][r + 1]) <> $FF) then
      GasError('an indirect ' + mn + ' through memory: unexpected encoding');
    sel := Ord(GasSecData[GasCur][r + 2]) and $C7;
    if mn = 'lcall' then sel := sel or (3 shl 3) else sel := sel or (5 shl 3);
    GasSecData[GasCur][r + 2] := Chr(sel);
    Exit;
  end;
  if (mn = 'ljmp') or (mn = 'ljmpl') or (mn = 'ljmpw') or (mn = 'lcall') or (mn = 'lcalll') or (mn = 'lcallw') then
  begin
    if not GasCode32 then GasError(mn + ' $sel, $off exists only in 16- and 32-bit code (use lretq or an indirect ljmp)');
    if GasSplitCount(ops) <> 2 then GasError(mn + ' takes $selector, $offset');
    a0 := GasSplitItem(ops, 0); a1 := GasSplitItem(ops, 1);
    if (a0 = '') or (a0[1] <> '$') or (a1 = '') or (a1[1] <> '$') then
      GasError(mn + ' takes $selector, $offset');
    sel := GasEvalConst(Copy(a0, 2, Length(a0) - 1));
    if (mn = 'ljmpw') or (mn = 'lcallw') or (GasCode16 and ((mn = 'ljmp') or (mn = 'lcall'))) then r := 2 else r := 4;
    if GasCode16 <> (r = 2) then GasEmitByte($66);
    if (mn = 'ljmp') or (mn = 'ljmpl') or (mn = 'ljmpw') then GasEmitByte($EA) else GasEmitByte($9A);
    GasEmitValue(Copy(a1, 2, Length(a1) - 1), r);
    GasEmitLE(sel, 2);
    Exit;
  end;
  if (mn = 'movabs') or (mn = 'movabsq') then
  begin
    if GasCode32 then GasError('.code32 has no movabs');
    if GasSplitCount(ops) <> 2 then GasError('movabs takes $value, %reg');
    a0 := GasSplitItem(ops, 0); a1 := GasSplitItem(ops, 1);
    { the moffs forms: a load from / a store to a 64-bit absolute address,
      with the accumulator only -- A0/A1 (load) and A2/A3 (store), 66 for
      %ax, REX.W for %rax. gcc's *movabs<mode>_1/_2 print them (gcc 4.8.5
      building gcc 14's gimple-if-to-switch.cc) }
    if (a0 <> '') and (a1 <> '') and (a0[1] <> '$') and (a0[1] <> '%') and
       ((a1 = '%rax') or (a1 = '%eax') or (a1 = '%ax') or (a1 = '%al')) then
    begin
      if a1 = '%ax' then GasEmitByte($66) else if a1 = '%rax' then GasEmitByte($48);
      if a1 = '%al' then GasEmitByte($A0) else GasEmitByte($A1);
      GasEmitValue(a0, 8);
      Exit;
    end;
    if (a1 <> '') and (a0 <> '') and (a1[1] <> '$') and (a1[1] <> '%') and
       ((a0 = '%rax') or (a0 = '%eax') or (a0 = '%ax') or (a0 = '%al')) then
    begin
      if a0 = '%ax' then GasEmitByte($66) else if a0 = '%rax' then GasEmitByte($48);
      if a0 = '%al' then GasEmitByte($A2) else GasEmitByte($A3);
      GasEmitValue(a1, 8);
      Exit;
    end;
    if (a0 = '') or (a0[1] <> '$') or not GasRegNum64(a1, r) then
      GasError('movabs: only $imm64, %reg64 and the accumulator moffs forms are supported: ' + ops);
    if r >= 8 then GasEmitByte($49) else GasEmitByte($48);
    GasEmitByte($B8 + (r and 7));
    GasEmitValue(Copy(a0, 2, Length(a0) - 1), 8);
    Exit;
  end;
  { .code16: the l forms are the 32-bit ones (0x66); the w forms are the
    16-bit ones, which need 0x66 everywhere else }
  if GasCode16 and ((mn = 'retl') or (mn = 'lretl') or (mn = 'iretl')) then GasEmitByte($66);
  if (not GasCode16) and ((mn = 'retw') or (mn = 'lretw') or (mn = 'iretw')) then GasEmitByte($66);
  if mn = 'retw' then mn := 'ret';
  if mn = 'lretw' then mn := 'lret';
  if mn = 'iretw' then mn := 'iret';
  if (mn = 'ret') or (mn = 'retq') or (mn = 'retl') then
  begin
    if ops <> '' then
    begin
      GasEmitByte($C2);
      GasEmitLE(GasEvalConst(Copy(ops, 2, Length(ops) - 1)), 2);
    end
    else GasEmitByte($C3);
    Exit;
  end;
  if mn = 'iretq' then
  begin
    if GasCode32 then GasError('.code32 has no iretq');
    GasEmitByte($48); GasEmitByte($CF);
    Exit;
  end;
  if (mn = 'iret') or (mn = 'iretl') then begin GasEmitByte($CF); Exit; end;
  { push $imm, width from the suffix and the mode: pushw is 2 bytes in every
    mode (0x66 outside .code16), pushl 4 (0x66 in .code16; none in 64-bit
    code), push the mode's default, pushq 8 (imm32 sign-extended). 6A ib
    when a constant fits a byte, else 68 iw/id. The suffix used to be
    ignored: `pushw $5` pushed 4 bytes in .code32 and left two stray bytes
    in .code16. bug-gas-push-immediate-ignored-its-width-suffix }
  if ((mn = 'push') or (mn = 'pushw') or (mn = 'pushl') or (mn = 'pushq')) and
     (GasTrim(ops) <> '') and (GasTrim(ops)[1] = '$') then
  begin
    if (mn = 'pushw') or ((mn = 'push') and GasCode16) then r := 2
    else if (mn = 'pushl') or ((mn = 'push') and GasCode32) then r := 4
    else r := 8;
    if (r = 4) and not GasCode32 then GasError('64-bit code has no pushl');
    if (r = 8) and GasCode32 then GasError('32-bit code has no pushq');
    a0 := Copy(GasTrim(ops), 2, Length(GasTrim(ops)) - 1);
    GasEval(a0, sel, k, pos0Int);
    { a symbolic pushq keeps the encoder's path: its imm32 is sign-extended,
      so it needs R_X86_64_32S, which GasEmitValue does not write }
    if (r = 8) and ((k >= 0) or (pos0Int >= 0)) then
    begin
      GasEncodeGeneric(mn, ops);
      Exit;
    end;
    if ((r = 2) and not GasCode16) or ((r = 4) and GasCode16) then GasEmitByte($66);
    if (k < 0) and (pos0Int < 0) and (sel >= -128) and (sel <= 127) then
    begin
      GasEmitByte($6A);
      GasEmitByte(Integer(sel and $FF));
      Exit;
    end;
    GasEmitByte($68);
    if r = 2 then GasEmitValue(a0, 2) else GasEmitValue(a0, 4);
    Exit;
  end;
  { push/pop of a segment register: 06/0E/16/1E (pop 07/17/1F), fs/gs as
    0F A0/A8 (pop A1/A9); a w/l suffix that is not the mode's default gets
    0x66. GRUB's boot.S `pushw %ds`. feature-gas-code16-16-bit-addressing }
  if ((mn = 'push') or (mn = 'pushw') or (mn = 'pushl') or (mn = 'pushq') or
      (mn = 'pop') or (mn = 'popw') or (mn = 'popl') or (mn = 'popq')) then
  begin
    a0 := GasLower(GasTrim(ops));
    r := -1;
    if a0 = '%es' then r := 0 else if a0 = '%cs' then r := 1 else if a0 = '%ss' then r := 2
    else if a0 = '%ds' then r := 3 else if a0 = '%fs' then r := 4 else if a0 = '%gs' then r := 5;
    if r >= 0 then
    begin
      if (not GasCode32) and (r < 4) then GasError('64-bit code has no ' + mn + ' ' + a0);
      if (mn[2] = 'o') and (r = 1) then GasError('there is no pop %cs');
      if GasCode16 and (mn[Length(mn)] = 'l') then GasEmitByte($66);
      if (not GasCode16) and (mn[Length(mn)] = 'w') then GasEmitByte($66);
      if r >= 4 then
      begin
        GasEmitByte($0F);
        if mn[2] = 'u' then GasEmitByte($A0 + 8 * (r - 4)) else GasEmitByte($A1 + 8 * (r - 4));
      end
      else if mn[2] = 'u' then GasEmitByte($06 + 8 * r)
      else GasEmitByte($07 + 8 * r);
      Exit;
    end;
  end;
  { pusha/popa (60/61): 16- and 32-bit code only; the w/l spelling picks
    the width, 0x66 when it is not the mode's default. GRUB's diskboot.S.
    feature-gas-code16-16-bit-addressing }
  if (ops = '') and ((mn = 'pusha') or (mn = 'pushaw') or (mn = 'pushal') or (mn = 'pushad') or
     (mn = 'popa') or (mn = 'popaw') or (mn = 'popal') or (mn = 'popad')) then
  begin
    if not GasCode32 then GasError('64-bit code has no ' + mn);
    if GasCode16 and ((mn[Length(mn)] = 'l') or (mn[Length(mn)] = 'd')) then GasEmitByte($66);
    if (not GasCode16) and (mn[Length(mn)] = 'w') then GasEmitByte($66);
    if mn[2] = 'u' then GasEmitByte($60) else GasEmitByte($61);
    Exit;
  end;
  { A string op written with its operands, `lodsb (%si), %al` (GRUB's
    cdboot.S): the operands are implied, so they are checked and dropped;
    a segment override on the source other than ds becomes a prefix. }
  { movsd/cmpsd with an %xmm operand or an immediate are SSE2, not string
    ops: libffi's `movsd 8(%rsi), %xmm1`. bug-gas-sse-movsd-taken-for-the-string-op }
  if (ops <> '') and (Length(mn) = 5) and (Pos('%xmm', GasLower(ops)) = 0) and
     (Pos('$', ops) = 0) and
     ((Copy(mn, 1, 4) = 'lods') or (Copy(mn, 1, 4) = 'stos') or (Copy(mn, 1, 4) = 'movs') or
      (Copy(mn, 1, 4) = 'cmps') or (Copy(mn, 1, 4) = 'scas')) then
  begin
    a0 := GasLower(GasNoSpace(ops));
    r := Pos(':(', a0);
    if (r = 4) and (a0[1] = '%') and (a0[3] = 's') then
    begin
      if Copy(a0, 2, 2) = 'es' then GasEmitByte($26)
      else if Copy(a0, 2, 2) = 'cs' then GasEmitByte($2E)
      else if Copy(a0, 2, 2) = 'ss' then GasEmitByte($36)
      else if Copy(a0, 2, 2) = 'fs' then GasEmitByte($64)
      else if Copy(a0, 2, 2) = 'gs' then GasEmitByte($65);
    end;
    if (Pos('(%si)', a0) = 0) and (Pos('(%di)', a0) = 0) and (Pos('(%esi)', a0) = 0) and
       (Pos('(%edi)', a0) = 0) and (Pos('(%rsi)', a0) = 0) and (Pos('(%rdi)', a0) = 0) then
      GasError(mn + ': its memory operands are (%si)/(%di)');
    if GasZeroOp(mn) then Exit;
  end;
  if (ops = '') and GasZeroOp(mn) then Exit;
  if (mn = 'lretq') then begin GasEmitByte($48); GasEmitByte($CB); Exit; end;
  if (mn = 'lret') or (mn = 'lretl') then begin GasEmitByte($CB); Exit; end;
  GasEncodeGeneric(mn, ops);
end;

{ ---- macros ---- }

function GasFindMacro(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to GasMacCount - 1 do
    if GasMacName[i] = nm then begin Result := i; Exit; end;
end;

{ The parameter list `a, b=1` or `a b=1` as one name per line. }
function GasArgComma(const args: AnsiString; k: Integer; var present: Boolean): AnsiString; forward;

{ the k-th parameter of `a, b=1` or `a b=1`, split as arguments are, so a
  default may hold blanks inside parentheses (Linux's FILL_RETURN_BUFFER
  `ftr2=(((1 << 0) << 16) | (( 3*32+21)))`) }
function GasParamName(const params: AnsiString; k: Integer; var defVal: AnsiString): AnsiString;
var st: Integer; item: AnsiString; present: Boolean;
begin
  Result := ''; defVal := '';
  item := GasArgComma(params, k, present);
  if not present then Exit;
  st := Pos('=', item);
  if st > 0 then
  begin
    defVal := GasTrim(Copy(item, st + 1, Length(item) - st));
    item := GasTrim(Copy(item, 1, st - 1));
  end;
  st := Pos(':', item);     { `n:req` }
  if st > 0 then item := Copy(item, 1, st - 1);
  Result := item;
end;

function GasParamCount(const params: AnsiString): Integer;
var d: AnsiString; n: Integer;
begin
  n := 0;
  while GasParamName(params, n, d) <> '' do Inc(n);
  Result := n;
end;

{ Arguments: comma-separated, or blank-separated when there is no comma. }
{ `name:vararg`, the last parameter: it takes every argument from its own
  on, as written (Linux's `.macro PUSH_REGS regs:vararg` / `.irp r, \regs`).
  feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
function GasParamIsVararg(const params: AnsiString; k: Integer): Boolean;
var item: AnsiString; present: Boolean; st: Integer;
begin
  item := GasArgComma(params, k, present);
  st := Pos('=', item);
  if st > 0 then item := Copy(item, 1, st - 1);
  st := Pos(':', item);
  Result := present and (st > 0) and (GasLower(GasTrim(Copy(item, st + 1, Length(item) - st))) = 'vararg');
end;

{ the arguments from the k-th on, comma-separated or blank-separated as given }
function GasArgRest(const args: AnsiString; k: Integer): AnsiString;
var i, n: Integer;
begin
  Result := '';
  if Pos(',', args) > 0 then
  begin
    n := GasSplitCount(args);
    for i := k to n - 1 do
    begin
      if i > k then Result := Result + ', ';
      Result := Result + GasTrim(GasSplitItem(args, i));
    end;
    Exit;
  end;
  n := 0; i := 1;
  while (i <= Length(args)) and (n < k) do
  begin
    while (i <= Length(args)) and ((args[i] = ' ') or (args[i] = #9)) do Inc(i);
    while (i <= Length(args)) and (args[i] <> ' ') and (args[i] <> #9) do Inc(i);
    Inc(n);
  end;
  Result := GasTrim(Copy(args, i, Length(args) - i + 1));
end;

{ an operator character: a blank next to one does not end a macro argument }
function GasArgOpChar(c: Char): Boolean;
begin
  Result := c in ['+', '-', '*', '/', '%', '|', '&', '^', '<', '>', '=', '!', '~'];
end;

{ the k-th of the comma-separated arguments, where a blank between two
  operands at depth 0 also separates, as in gas: Linux's getuser.S
  `UACCESS movzbl (%rax),%edx` is three arguments, and
  `PUSH_AND_CLEAR_REGS save_ret=0 unwind_hint=1` two. A blank beside an
  operator (`1 + 2`) does not. Quotes and parentheses are kept whole. }
function GasArgComma(const args: AnsiString; k: Integer; var present: Boolean): AnsiString;
var i, j, n, cnt, st, depth, t: Integer; item: AnsiString; q: Boolean;
begin
  present := False;
  Result := '';
  cnt := 0;
  n := GasSplitCount(args);
  for i := 0 to n - 1 do
  begin
    item := GasTrim(GasSplitItem(args, i));
    st := 1; depth := 0; q := False;
    j := 1;
    while j <= Length(item) + 1 do
    begin
      if j > Length(item) then
      begin
        if cnt = k then begin Result := GasTrim(Copy(item, st, j - st)); present := True; Exit; end;
        Inc(cnt);
        Break;
      end;
      if item[j] = '"' then q := not q
      else if (not q) and (item[j] = '''') and (j < Length(item)) then
      begin
        { a character constant, 'c or 'c', whole: Linux's
          `print_reg 'r', '8', ' ', ':', %r8` (relocate_kernel_64.S) passes
          a blank as one. feature-nodisx-linux-recipe }
        Inc(j);
        if (item[j] = '\') and (j < Length(item)) then Inc(j);
        Inc(j);
        if (j <= Length(item)) and (item[j] = '''') then Inc(j);
        Continue;
      end
      else if not q then
      begin
        if item[j] = '(' then Inc(depth)
        else if (item[j] = ')') and (depth > 0) then Dec(depth)
        else if ((item[j] = ' ') or (item[j] = #9)) and (depth = 0) and (j > st) and
                not GasArgOpChar(item[j - 1]) then
        begin
          { the next non-blank: an operator joins, anything else starts
            the next argument }
          t := j;
          while (t <= Length(item)) and ((item[t] = ' ') or (item[t] = #9)) do Inc(t);
          { `%` before a letter is a register, not modulo: Linux's
            `SWITCH_TO_USER_CR3 \scratch_reg \scratch_reg2` passes two }
          if (t <= Length(item)) and (not GasArgOpChar(item[t]) or
             ((item[t] = '%') and (t < Length(item)) and (GasLower(item[t + 1])[1] in ['a'..'z']))) then
          begin
            if cnt = k then begin Result := GasTrim(Copy(item, st, j - st)); present := True; Exit; end;
            Inc(cnt);
            st := t;
          end;
          j := t;
          Continue;
        end;
      end;
      Inc(j);
    end;
  end;
end;

function GasArg(const args: AnsiString; k: Integer; var present: Boolean): AnsiString;
var i, n, st: Integer; s: AnsiString;
begin
  present := False;
  Result := '';
  { with or without commas: blanks inside parentheses or quotes do not
    separate (`__CLEAR_CPU_BUFFERS ( 3*32+18)` is one argument) }
  Result := GasArgComma(args, k, present);
  Exit;
  s := args;
  n := 0; i := 1;
  while i <= Length(s) do
  begin
    while (i <= Length(s)) and ((s[i] = ' ') or (s[i] = #9)) do Inc(i);
    if i > Length(s) then Break;
    st := i;
    while (i <= Length(s)) and (s[i] <> ' ') and (s[i] <> #9) do Inc(i);
    if n = k then
    begin
      Result := Copy(s, st, i - st);
      present := True;
      Exit;
    end;
    Inc(n);
  end;
end;

{ a line of a macro or .rept body, split into statements at `;` outside
  quotes, as the source text is: an argument may bring several (Linux's
  ALTERNATIVE_2 "...", "mov $(\nr/2), \reg; 771: ANNOTATE type=7; ...") }
procedure GasRunLine(const line: AnsiString);
var i, st: Integer; q: Boolean;
begin
  if Pos(';', line) = 0 then begin GasLineStmt(line); Exit; end;
  q := False; st := 1;
  i := 1;
  while i <= Length(line) do
  begin
    if q then
    begin
      if (line[i] = '\') and (i < Length(line)) then Inc(i)
      else if line[i] = '"' then q := False;
    end
    else if line[i] = '"' then q := True
    else if line[i] = ';' then
    begin
      GasLineStmt(Copy(line, st, i - st));
      st := i + 1;
    end;
    Inc(i);
  end;
  GasLineStmt(Copy(line, st, Length(line) - st + 1));
end;

procedure GasExpandMacro(mi: Integer; const args: AnsiString);
var body, nm, val, d, line, outText: AnsiString; i, j, k, np, best, bestLen, na, pi: Integer; present, anyKw: Boolean;
    names, vals, defs, al: array of AnsiString; kwSet: array of Boolean;
begin
  Inc(GasDepth);
  if GasDepth > 100 then GasError('macro expansion nested over 100 deep: ' + GasMacName[mi]);
  np := GasParamCount(GasMacParams[mi]);
  SetLength(names, np);
  SetLength(vals, np);
  SetLength(defs, np);
  SetLength(kwSet, np);
  for k := 0 to np - 1 do
  begin
    names[k] := GasParamName(GasMacParams[mi], k, d);
    defs[k] := d;
    vals[k] := '';
    kwSet[k] := False;
  end;
  { the arguments, and which of them are `name=value` (keyword) ones: Linux's
    `UNWIND_HINT type=UNWIND_HINT_TYPE_CALL`, `ANNOTATE type=...`.
    feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  na := 0;
  SetLength(al, 0);
  while True do
  begin
    val := GasArg(args, na, present);
    if not present then Break;
    SetLength(al, na + 1);
    al[na] := GasTrim(val);
    Inc(na);
  end;
  anyKw := False;
  for j := 0 to na - 1 do
  begin
    val := al[j];
    i := 1;
    while (i <= Length(val)) and GasIsIdChar(val[i]) do Inc(i);
    k := i;
    while (k <= Length(val)) and ((val[k] = ' ') or (val[k] = #9)) do Inc(k);
    if (i > 1) and (k <= Length(val)) and (val[k] = '=') and ((k = Length(val)) or (val[k + 1] <> '=')) then
    begin
      nm := Copy(val, 1, i - 1);
      for best := 0 to np - 1 do
        if names[best] = nm then
        begin
          vals[best] := GasTrim(Copy(val, k + 1, Length(val) - k));
          kwSet[best] := True;
          al[j] := #0;   { taken }
          anyKw := True;
          Break;
        end;
    end;
  end;
  pi := 0;
  for k := 0 to np - 1 do
  begin
    if kwSet[k] then
    begin
      val := vals[k];
      present := True;
    end
    else if (k = np - 1) and (not anyKw) and GasParamIsVararg(GasMacParams[mi], k) then
    begin
      val := GasArgRest(args, k);
      present := val <> '';
    end
    else
    begin
      while (pi < na) and (al[pi] = #0) do Inc(pi);
      present := pi < na;
      if present then begin val := al[pi]; Inc(pi); end else val := '';
    end;
    { a quoted argument loses its quotes, as in gas: GRUB's machdep.S passes
      `"(\beg+1)"` so the space-free expression stays one argument.
      feature-gas-conditional-assembly }
    if (Length(val) >= 2) and (val[1] = '"') and (val[Length(val)] = '"') then
      val := Copy(val, 2, Length(val) - 2);
    if (not present) or (val = '') then val := defs[k];
    vals[k] := val;
  end;
  Inc(GasMacCounter);
  body := GasMacBody[mi];
  outText := '';
  i := 1;
  while i <= Length(body) do
  begin
    if (body[i] = '\') and (i < Length(body)) then
    begin
      if body[i + 1] = '@' then
      begin
        outText := outText + AIntToStr(GasMacCounter - 1);
        i := i + 2;
        Continue;
      end;
      if (body[i + 1] = '(') and (i + 2 <= Length(body)) and (body[i + 2] = ')') then
      begin
        i := i + 3;
        Continue;
      end;
      best := -1; bestLen := 0;
      for k := 0 to np - 1 do
      begin
        nm := names[k];
        if (Length(nm) > bestLen) and (Copy(body, i + 1, Length(nm)) = nm) then
        begin
          best := k; bestLen := Length(nm);
        end;
      end;
      if best >= 0 then
      begin
        outText := outText + vals[best];
        i := i + 1 + bestLen;
        Continue;
      end;
    end;
    outText := outText + body[i];
    Inc(i);
  end;
  { run each line }
  j := 1;
  for i := 1 to Length(outText) + 1 do
    if (i > Length(outText)) or (outText[i] = #10) then
    begin
      line := Copy(outText, j, i - j);
      GasRunLine(line);
      j := i + 1;
    end;
  Dec(GasDepth);
end;

{ ---- directives ---- }


{$ifndef PXX_NO_AARCH64}
{ ---- aarch64 instructions (GasA64) ----
  One statement through casm_a64.inc's encoder, which writes AsmBytes. What
  names a symbol is taken out first and becomes a fixup here: bl, adr, adrp,
  ldr (literal) and the :lo12: operand of add/ldr/str. A branch to a label
  (b, b.cond, cbz, tbz) is encoded by casm_a64 with its own label fixup,
  which is turned into a gas fixup, so it may reach any symbol. }
procedure GasA64Put(fixKind: Integer; const target: AnsiString);
var i, k: Integer; base: Int64; c: Int64; p, m: Integer;
    fc: array[0..CA64_MAX_LBL] of Int64; fp, fm: array[0..CA64_MAX_LBL] of Integer;
begin
  base := GasCurOff;
  { every target first: `.` in one is this instruction's address, not the
    next one's }
  if fixKind >= 0 then GasEval(target, c, p, m);
  for i := 0 to CA64FixCount - 1 do GasEval(CA64FixName[i], fc[i], fp[i], fm[i]);
  for i := 0 to AsmBytesCount - 1 do GasEmitByte(AsmBytes[i]);
  if fixKind >= 0 then GasAddFix(GasCur, base, 4, fixKind, c, p, m, base + 4);
  for i := 0 to CA64FixCount - 1 do
  begin
    case CA64FixKind[i] of
      26: if (AsmBytes[CA64FixPos[i] + 3] and $FC) = $94 then k := GFK_A64_CALL26 else k := GFK_A64_B26;
      19: k := GFK_A64_B19;
    else k := GFK_A64_B14;
    end;
    GasAddFix(GasCur, base + CA64FixPos[i], 4, k, fc[i], fp[i], fm[i], base + CA64FixPos[i] + 4);
  end;
  CA64FixCount := 0;
end;

{ each `#expr` that is not a plain number, worked out by gas's evaluator:
  `#(38 * 8)`, `#~4095`, `#SOME_EQU`. One that names a label is left. }
function GasA64Imms(const ops: AnsiString): AnsiString;
var i, j, depth: Integer; e: AnsiString; c: Int64; p, m: Integer; plain: Boolean;
begin
  Result := '';
  i := 1;
  while i <= Length(ops) do
  begin
    if (ops[i] <> '#') or ((i < Length(ops)) and (ops[i + 1] = ':')) then
    begin
      Result := Result + ops[i];
      Inc(i);
      Continue;
    end;
    j := i + 1; depth := 0;
    while (j <= Length(ops)) and not ((depth = 0) and ((ops[j] = ',') or (ops[j] = ']') or (ops[j] = '!'))) do
    begin
      if ops[j] = '(' then Inc(depth) else if ops[j] = ')' then Dec(depth);
      Inc(j);
    end;
    e := GasTrim(Copy(ops, i + 1, j - i - 1));
    plain := e <> '';
    for p := 1 to Length(e) do
      if not (e[p] in ['0'..'9', 'a'..'f', 'A'..'F', 'x', 'X', '-']) then plain := False;
    if not plain and (e <> '') then
    begin
      GasEval(e, c, p, m);
      if (p < 0) and (m < 0) then e := AInt64ToStr(c);
    end;
    Result := Result + '#' + e;
    i := j;
  end;
end;

{ `ldr Rt, =expr`: a value one mov builds is that mov (as gas and llvm-mc
  do), anything else a literal in the pool of its section, written at
  .ltorg / .pool or at the end of the file. }
var
  GasLitSec, GasLitSz: array of Integer;
  GasLitVal, GasLitSym: array of AnsiString;
  GasLitCount, GasLitSeq: Integer;

function GasA64MovFits(v: Int64; is64: Boolean): Boolean;
var w, a, b, c: Integer; v2: Int64;
begin
  Result := True;
  if not is64 then v := v and $FFFFFFFF;
  v2 := not v;
  if not is64 then v2 := v2 and $FFFFFFFF;
  for w := 0 to 1 + 2 * Ord(is64) do
    if ((v and not (Int64($FFFF) shl (16 * w))) = 0) or ((v2 and not (Int64($FFFF) shl (16 * w))) = 0) then Exit;
  Result := CA64Bitmask(v, is64, a, b, c);
end;

{ the pool entries of section sec (all sections when sec < 0) }
procedure GasA64FlushLits(sec: Integer);
var i, keep, saved: Integer;
begin
  saved := GasCur;
  keep := 0;
  for i := 0 to GasLitCount - 1 do
    if (sec < 0) or (GasLitSec[i] = sec) then
    begin
      GasCur := GasLitSec[i];
      GasAlign(GasLitSz[i], 0, True, -1);
      GasDefine(GasSym(GasLitSym[i]));
      GasEmitValue(GasLitVal[i], GasLitSz[i]);
    end
    else
    begin
      GasLitSec[keep] := GasLitSec[i]; GasLitSz[keep] := GasLitSz[i];
      GasLitVal[keep] := GasLitVal[i]; GasLitSym[keep] := GasLitSym[i];
      Inc(keep);
    end;
  GasLitCount := keep;
  GasCur := saved;
end;

procedure GasA64Instr(const mnIn, opsIn: AnsiString);
var mn, ops, r0, rest, t, sym: AnsiString; i, k, rd, sz: Integer; is64: Boolean; w: Int64;
begin
  mn := GasLower(mnIn);
  ops := GasA64Imms(GasTrim(opsIn));
  CA64Where := GasFile + ':' + AIntToStr(GasLineNo);
  if GasSecType[GasCur] = 8 then GasError('an instruction in a @nobits section');
  AsmBytesCount := 0; CA64LblCount := 0; CA64FixCount := 0;
  GasInData := False;
  { the first operand and the rest }
  k := Pos(',', ops);
  if k > 0 then begin r0 := GasTrim(Copy(ops, 1, k - 1)); rest := GasTrim(Copy(ops, k + 1, Length(ops) - k)); end
  else begin r0 := ops; rest := ''; end;
  if ((mn = 'ldr') or (mn = 'ldrsw')) and (rest <> '') and (rest[1] = '=') then
  begin
    CA64Line := mn + ' ' + ops;
    if not CA64RegOf(r0, rd, is64) then GasError(mn + ' takes a register first: ' + ops);
    t := GasTrim(Copy(rest, 2, Length(rest) - 1));
    GasEval(t, w, i, k);
    if (mn = 'ldr') and (i < 0) and (k < 0) and GasA64MovFits(w, is64) then
    begin
      CA64EncodeLine('mov ' + r0 + ', #' + AInt64ToStr(w));
      GasA64Put(-1, '');
      Exit;
    end;
    { the same value again in this pool: its literal, as llvm-mc does }
    if is64 and (mn = 'ldr') then sz := 8 else sz := 4;
    for i := 0 to GasLitCount - 1 do
      if (GasLitSec[i] = GasCur) and (GasLitSz[i] = sz) and (GasLitVal[i] = t) then
      begin
        if mn = 'ldrsw' then w := $98000000 else if is64 then w := $58000000 else w := $18000000;
        CA64Word(w or rd);
        GasA64Put(GFK_A64_LD19, GasLitSym[i]);
        Exit;
      end;
    if GasLitCount >= Length(GasLitSec) then
    begin
      SetLength(GasLitSec, GasLitCount * 2 + 16); SetLength(GasLitSz, GasLitCount * 2 + 16);
      SetLength(GasLitVal, GasLitCount * 2 + 16); SetLength(GasLitSym, GasLitCount * 2 + 16);
    end;
    GasLitSec[GasLitCount] := GasCur;
    if is64 and (mn = 'ldr') then GasLitSz[GasLitCount] := 8 else GasLitSz[GasLitCount] := 4;
    GasLitVal[GasLitCount] := t;
    GasLitSym[GasLitCount] := '.Lpxx_lit' + AIntToStr(GasLitSeq);
    Inc(GasLitSeq);
    if mn = 'ldrsw' then w := $98000000 else if is64 then w := $58000000 else w := $18000000;
    CA64Word(w or rd);
    GasA64Put(GFK_A64_LD19, GasLitSym[GasLitCount]);
    Inc(GasLitCount);
    Exit;
  end;
  if mn = 'bl' then
  begin
    CA64Word($94000000);
    GasA64Put(GFK_A64_CALL26, ops);
    Exit;
  end;
  if (mn = 'adr') or (mn = 'adrp') or
     (((mn = 'ldr') or (mn = 'ldrsw')) and (rest <> '') and (rest[1] <> '[') and (rest[1] <> '=')) then
  begin
    CA64Line := mn + ' ' + ops;
    if not CA64RegOf(r0, rd, is64) then GasError(mn + ' takes a register first: ' + ops);
    if mn = 'adr' then begin CA64Word($10000000 or rd); GasA64Put(GFK_A64_ADR, rest); end
    else if mn = 'adrp' then begin CA64Word($90000000 or rd); GasA64Put(GFK_A64_ADRP, rest); end
    else
    begin
      if mn = 'ldrsw' then w := $98000000 else if is64 then w := $58000000 else w := $18000000;
      CA64Word(w or rd);
      GasA64Put(GFK_A64_LD19, rest);
    end;
    Exit;
  end;
  k := Pos(':lo12:', GasLower(ops));
  if k > 0 then
  begin
    { the symbol runs to the operand's end: a comma or ] }
    i := k + 6;
    while (i <= Length(ops)) and (ops[i] <> ',') and (ops[i] <> ']') do Inc(i);
    sym := GasTrim(Copy(ops, k + 6, i - k - 6));
    t := Copy(ops, 1, k - 1) + '0' + Copy(ops, i, Length(ops) - i + 1);
    CA64EncodeLine(mn + ' ' + t);
    if (mn = 'add') then k := GFK_A64_ADDLO
    else
    begin
      sz := 0;
      if (mn = 'ldrb') or (mn = 'strb') or (mn = 'ldrsb') then sz := 1
      else if (mn = 'ldrh') or (mn = 'strh') or (mn = 'ldrsh') then sz := 2
      else if mn = 'ldrsw' then sz := 4
      else if (mn = 'ldr') or (mn = 'str') then
        case GasLower(r0)[1] of
          'x', 'd': sz := 8;
          'w', 's': sz := 4;
          'q': sz := 16;
          'h': sz := 2;
          'b': sz := 1;
        end;
      case sz of
        1: k := GFK_A64_LDST8;
        2: k := GFK_A64_LDST16;
        4: k := GFK_A64_LDST32;
        8: k := GFK_A64_LDST64;
        16: k := GFK_A64_LDST128;
      else GasError(':lo12: on ' + mn + ', which is not add, ldr or str');
      end;
    end;
    GasA64Put(k, sym);
    Exit;
  end;
  if ops = '' then CA64EncodeLine(mn) else CA64EncodeLine(mn + ' ' + ops);
  GasA64Put(-1, '');
end;
{$endif}

procedure GasDirective(const dirIn, rest: AnsiString);
var dir, a, b, t, flags, typ: AnsiString; n, i, k: Integer; v, fill, cnt: Int64; haveF: Boolean;
    savedPrev, savedCur: Integer;
begin
  dir := GasLower(dirIn);
  GasInData := (dir = '.byte') or (dir = '.word') or (dir = '.xword') or (dir = '.dword') or (dir = '.short') or (dir = '.hword') or
    (dir = '.2byte') or (dir = '.long') or (dir = '.int') or (dir = '.4byte') or (dir = '.quad') or
    (dir = '.8byte') or (dir = '.octa') or (dir = '.value') or (dir = '.ascii') or (dir = '.asciz') or
    (dir = '.string') or (dir = '.skip') or (dir = '.space') or (dir = '.zero') or (dir = '.fill') or
    (dir = '.incbin') or (dir = '.uleb128') or (dir = '.sleb128') or (dir = '.single') or
    (dir = '.float') or (dir = '.double') or (dir = '.base64');
  if (dir = '.text') or (dir = '.data') or (dir = '.bss') then
  begin
    if GasTrim(rest) <> '' then GasSubPending := GasEvalConst(GasTrim(rest));
    GasSwitchTo(dir, '', '', False);
    Exit;
  end;
  if dir = '.popsection' then
  begin
    if GasPushN = 0 then GasError('.popsection without .pushsection');
    Dec(GasPushN);
    GasSubClose;
    GasCur := GasPushCur[GasPushN]; GasPrev := GasPushPrev[GasPushN];
    GasSubOpen(GasPushSub[GasPushN]);
    Exit;
  end;
  if (dir = '.section') or (dir = '.pushsection') then
  begin
    i := 1;
    if dir = '.pushsection' then
    begin
      if GasPushN >= Length(GasPushCur) then
      begin
        SetLength(GasPushCur, GasPushN + 16);
        SetLength(GasPushPrev, GasPushN + 16);
        SetLength(GasPushSub, GasPushN + 16);
      end;
      GasPushCur[GasPushN] := GasCur; GasPushPrev[GasPushN] := GasPrev;
      GasPushSub[GasPushN] := GasSubCur;
      Inc(GasPushN);
      { `.pushsection NAME, SUBSECTION, "flags"`: a number second }
      if GasSplitCount(rest) >= 2 then
      begin
        b := GasTrim(GasSplitItem(rest, 1));
        if (b <> '') and (b[1] >= '0') and (b[1] <= '9') then
        begin
          GasSubPending := GasEvalConst(b);
          i := 2;
        end;
      end;
    end;
    a := GasSplitItem(rest, 0);
    if (a <> '') and (a[1] = '"') then a := Copy(a, 2, Length(a) - 2);
    flags := ''; typ := ''; haveF := False;
    if GasSplitCount(rest) >= i + 1 then
    begin
      b := GasSplitItem(rest, i);
      if (Length(b) >= 2) and (b[1] = '"') then
      begin
        flags := Copy(b, 2, Length(b) - 2);
        haveF := True;
      end;
    end;
    if GasSplitCount(rest) >= i + 2 then
    begin
      t := GasSplitItem(rest, i + 1);
      if (t <> '') and ((t[1] = '@') or (t[1] = '%')) then typ := GasLower(Copy(t, 2, Length(t) - 1))
      else typ := GasLower(t);
    end;
    { an "M" section's entry size, after the type }
    GasPendingEntSize := 0;
    if haveF and (Pos('M', flags) > 0) and (GasSplitCount(rest) >= i + 3) then
      GasPendingEntSize := GasEvalConst(GasTrim(GasSplitItem(rest, i + 2)));
    if a = '' then GasError('.section needs a name');
    GasSwitchTo(a, flags, typ, haveF);
    Exit;
  end;
  if dir = '.previous' then
  begin
    GasSubClose;
    k := GasCur; GasCur := GasPrev; GasPrev := k;
    GasSubOpen(0);
    Exit;
  end;
  if dir = '.incbin' then
  begin
    { .incbin "FILE"[, SKIP[, COUNT]]: the file's bytes, as gas reads them
      (a path from the current directory); Linux's rmpiggy.S takes
      realmode.bin so. feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
    a := GasTrim(GasSplitItem(rest, 0));
    if (Length(a) >= 2) and (a[1] = '"') and (a[Length(a)] = '"') then a := Copy(a, 2, Length(a) - 2);
    if a = '' then GasError('.incbin needs a file name');
    t := '';
    LoadFile(a, t);
    { LoadFile answers '' for a file it cannot open: an empty file is refused too }
    if t = '' then GasError('.incbin: cannot open ' + a + ' (or it is empty)');
    k := 0;
    if GasSplitCount(rest) > 1 then k := Integer(GasEvalConst(GasSplitItem(rest, 1)));
    n := Length(t) - k;
    if GasSplitCount(rest) > 2 then n := Integer(GasEvalConst(GasSplitItem(rest, 2)));
    if (k < 0) or (n < 0) or (k + n > Length(t)) then GasError('.incbin: skip and count go past the end of ' + a);
    for i := 1 to n do GasEmitByte(Ord(t[k + i]));
    Exit;
  end;
  if dir = '.code32' then begin GasCode32 := True; GasCode16 := False; GasCode16Gcc := False; Exit; end;
  { aarch64: the architecture level; the encoder knows one instruction set }
  if GasA64 and ((dir = '.arch') or (dir = '.arch_extension') or (dir = '.cpu')) then Exit;
{$ifndef PXX_NO_AARCH64}
  if GasA64 and ((dir = '.ltorg') or (dir = '.pool')) then begin GasA64FlushLits(GasCur); Exit; end;
{$endif}
  if dir = '.code64' then
  begin
    { 64-bit code in an i386 object, as gas allows: Linux's realmode
      trampoline_64.S ends in `.code64 ... jmpq *tr_start(%rip)`; its
      relocations become i386 ones (GasRelTo386), as gas makes them }
    GasCode32 := False; GasCode16 := False; GasCode16Gcc := False; Exit;
  end;
  if dir = '.code16' then begin GasCode32 := True; GasCode16 := True; GasCode16Gcc := False; Exit; end;
  { .code16gcc, what gcc -m16 writes (Linux's arch/x86/boot): 16-bit code in
    which call, ret, push, pop, leave, enter, pushf, popf and iret without a
    size suffix are the 32-bit ones, as gas has it }
  if dir = '.code16gcc' then begin GasCode32 := True; GasCode16 := True; GasCode16Gcc := True; Exit; end;
  if (dir = '.intel_syntax') then GasError('.intel_syntax is not supported; this frontend reads AT&T');
  if (dir = '.att_syntax') or (dir = '.file') or (dir = '.ident') or (dir = '.loc') or
     (dir = '.hidden') or (dir = '.protected') or (dir = '.internal') or
     (dir = '.extern') or GasStartsWith(dir, '.cfi_') then Exit;
  if (dir = '.globl') or (dir = '.global') or (dir = '.weak') or (dir = '.local') then
  begin
    n := GasSplitCount(rest);
    for i := 0 to n - 1 do
    begin
      k := GasSym(GasSplitItem(rest, i));
      if dir = '.weak' then begin GasSymWeak[k] := True; GasSymGlobal[k] := True; end
      else if dir = '.local' then begin GasSymGlobal[k] := False; GasSymLocalDecl[k] := True; end
      else GasSymGlobal[k] := True;
    end;
    Exit;
  end;
  if dir = '.size' then
  begin
    if GasSplitCount(rest) < 2 then GasError('.size needs a symbol and a size');
    k := GasSym(GasTrim(GasSplitItem(rest, 0)));
    GasEval(GasSplitItem(rest, 1), v, n, i);
    if (n >= 0) and (i >= 0) then GasProvFold(v, n, i);
    { a size the labels do not give yet (a forward one) is left 0 }
    if (n < 0) and (i < 0) then GasSymSz[k] := v;
    Exit;
  end;
  if dir = '.type' then
  begin
    { `.type NAME, @function`, and as Linux's linkage.h writes it, `.type
      NAME STT_FUNC` (a blank, and the ELF name): gas takes both }
    a := GasTrim(rest);
    i := 1;
    while (i <= Length(a)) and (a[i] <> ',') and (a[i] <> ' ') and (a[i] <> #9) do Inc(i);
    k := GasSym(Copy(a, 1, i - 1));
    while (i <= Length(a)) and ((a[i] = ',') or (a[i] = ' ') or (a[i] = #9)) do Inc(i);
    t := GasLower(GasTrim(Copy(a, i, Length(a) - i + 1)));
    if (t <> '') and ((t[1] = '@') or (t[1] = '%') or (t[1] = '"')) then t := Copy(t, 2, Length(t) - 1);
    if (t <> '') and (t[Length(t)] = '"') then t := Copy(t, 1, Length(t) - 1);
    if (t = 'function') or (t = 'stt_func') then GasSymType[k] := 2
    else if (t = 'object') or (t = 'stt_object') then GasSymType[k] := 1
    else if (t = 'notype') or (t = 'stt_notype') then GasSymType[k] := 0
    else if (t = 'tls_object') or (t = 'stt_tls') then GasSymType[k] := 6
    else if (t = 'gnu_indirect_function') or (t = 'stt_gnu_ifunc') then GasSymType[k] := 10
    else if (t = 'common') or (t = 'stt_common') then GasSymType[k] := 5
    else GasError('.type ' + t + ' is not supported');
    Exit;
  end;
  if (dir = '.set') or (dir = '.equ') or (dir = '.equiv') then
  begin
    GasLineStmt(GasSplitItem(rest, 0) + ' = ' + Copy(rest, Pos(',', rest) + 1, Length(rest)));
    Exit;
  end;
  { `.value`: two bytes on x86, as `.short` -- gcc 4.7.4's DWARF output
    (the .debug_info version and abbrev fields) uses it }
  if (dir = '.byte') or (dir = '.word') or (dir = '.short') or (dir = '.hword') or (dir = '.2byte') or
     (dir = '.value') or
     (dir = '.long') or (dir = '.int') or (dir = '.4byte') or (dir = '.quad') or (dir = '.8byte') or
     (dir = '.xword') or (dir = '.dword') or (GasA64 and (dir = '.inst')) then
  begin
    if (dir = '.byte') then k := 1
    else if GasA64 and ((dir = '.word') or (dir = '.inst')) then k := 4
    else if (dir = '.xword') or (dir = '.dword') then k := 8
    else if (dir = '.word') or (dir = '.short') or (dir = '.hword') or (dir = '.2byte') or (dir = '.value') then k := 2
    else if (dir = '.quad') or (dir = '.8byte') then k := 8
    else k := 4;
    n := GasSplitCount(rest);
    for i := 0 to n - 1 do GasEmitValue(GasSplitItem(rest, i), k);
    Exit;
  end;
  if dir = '.base64' then
  begin
    n := GasSplitCount(rest);
    for i := 0 to n - 1 do GasEmitBase64(GasSplitItem(rest, i));
    Exit;
  end;
  if (dir = '.ascii') or (dir = '.asciz') or (dir = '.string') then
  begin
    n := GasSplitCount(rest);
    for i := 0 to n - 1 do GasEmitString(GasSplitItem(rest, i), dir <> '.ascii');
    Exit;
  end;
  if (dir = '.comm') or (dir = '.lcomm') then
  begin
    if GasSplitCount(rest) < 2 then GasError(dir + ' needs a symbol and a size');
    k := GasSym(GasTrim(GasSplitItem(rest, 0)));
    cnt := GasEvalConst(GasSplitItem(rest, 1));
    { no alignment given: gas's, by the size (8 for 8 bytes and more) }
    if cnt >= 8 then v := 8 else if cnt >= 4 then v := 4 else if cnt >= 2 then v := 2 else v := 1;
    if GasSplitCount(rest) >= 3 then v := GasEvalConst(GasSplitItem(rest, 2));
    if v < 1 then v := 1;
    GasSymType[k] := 1;
    if (dir = '.lcomm') or GasSymLocalDecl[k] then
    begin
      { a local object in .bss, after all of .bss the file writes (gas's
        place: Linux's arch/x86/boot/cpuflags.c `static int loaded_flags`
        before its other .bss) }
      if GasLComN >= Length(GasLComSym) then
      begin
        SetLength(GasLComSym, 2 * GasLComN + 8);
        SetLength(GasLComCnt, 2 * GasLComN + 8);
        SetLength(GasLComAl, 2 * GasLComN + 8);
      end;
      GasLComSym[GasLComN] := k; GasLComCnt[GasLComN] := cnt; GasLComAl[GasLComN] := v;
      Inc(GasLComN);
      GasSymSz[k] := cnt;
    end
    else
    begin
      if GasSymSec[k] <> -1 then GasError('.comm of the defined symbol ' + GasSymName[k]);
      GasSymComSize[k] := cnt;
      GasSymComAlign[k] := v;
      GasSymGlobal[k] := True;
    end;
    Exit;
  end;
  { .uleb128 / .sleb128: a constant in gas's shortest form; a symbol
    difference (an LSDA's call-site offsets, morestack.S) in a fixed four
    bytes, patched once the code is laid out -- a padded LEB128 reads the
    same, and the length never changes between passes }
  if (dir = '.uleb128') or (dir = '.sleb128') then
  begin
    n := GasSplitCount(rest);
    for i := 0 to n - 1 do
    begin
      GasEval(GasSplitItem(rest, i), v, k, savedCur);
      if (k < 0) and (savedCur < 0) then
      begin
        if dir = '.uleb128' then
          repeat
            fill := v and $7F;
            v := v shr 7;
            if v <> 0 then fill := fill or $80;
            GasEmitByte(Integer(fill));
          until v = 0
        else
          repeat
            fill := v and $7F;
            if v < 0 then v := not ((not v) shr 7) else v := v shr 7;
            if ((v = 0) and ((fill and $40) = 0)) or ((v = -1) and ((fill and $40) <> 0)) then
            begin
              GasEmitByte(Integer(fill));
              Break;
            end;
            GasEmitByte(Integer(fill or $80));
          until False;
      end
      else
      begin
        cnt := GasCurOff;
        GasEmitByte($80); GasEmitByte($80); GasEmitByte($80); GasEmitByte(0);
        if dir = '.uleb128' then
          GasAddFix(GasCur, cnt, 4, GFK_ULEB4, v, k, savedCur, cnt + 4)
        else
          GasAddFix(GasCur, cnt, 4, GFK_SLEB4, v, k, savedCur, cnt + 4);
      end;
    end;
    Exit;
  end;
  if (dir = '.skip') or (dir = '.space') or (dir = '.zero') then
  begin
    cnt := GasEvalConst(GasSplitItem(rest, 0));
    fill := 0;
    if (dir <> '.zero') and (GasSplitCount(rest) >= 2) then fill := GasEvalConst(GasSplitItem(rest, 1));
    if cnt < 0 then GasError(dir + ' of a negative size');
    { gas ignores `.skip 0` but it still counts as data before an
      alignment's nops (one 0x90 first): Linux's ALTERNATIVE ends every
      original with a `.skip` that is usually 0 (retpoline.S).
      feature-nodisx-linux-recipe }
    if (cnt = 0) and (GasCur < GasSecCount) and (GasSecType[GasCur] <> 8) then
      GasSecTailData[GasCur] := True;
    GasEmitFill(cnt, Integer(fill));
    Exit;
  end;
  if dir = '.fill' then
  begin
    cnt := GasEvalConst(GasSplitItem(rest, 0));
    k := 1; v := 0;
    if GasSplitCount(rest) >= 2 then k := Integer(GasEvalConst(GasSplitItem(rest, 1)));
    if GasSplitCount(rest) >= 3 then v := GasEvalConst(GasSplitItem(rest, 2));
    if k > 8 then k := 8;
    while cnt > 0 do begin GasEmitLE(v, k); Dec(cnt); end;
    Exit;
  end;
  if (dir = '.balign') or (dir = '.p2align') or (dir = '.align') then
  begin
    v := GasEvalConst(GasSplitItem(rest, 0));
    if (dir = '.p2align') or (GasA64 and (dir = '.align')) then v := Int64(1) shl Integer(v);
    fill := 0; haveF := False;
    if (GasSplitCount(rest) >= 2) and (GasSplitItem(rest, 1) <> '') then
    begin
      fill := GasEvalConst(GasSplitItem(rest, 1));
      haveF := True;
    end;
    cnt := -1;
    if (GasSplitCount(rest) >= 3) and (GasSplitItem(rest, 2) <> '') then
      cnt := GasEvalConst(GasSplitItem(rest, 2));
    GasAlign(v, Integer(fill), haveF, cnt);
    Exit;
  end;
  if dir = '.org' then
  begin
    { `.org label + N`, label already defined in THIS section, is an offset in
      the section like a constant one (GNU as). libffi's x86/unix64.S lays
      out its jump tables with `E(BASE, X)` = `.balign 8; .org BASE + X * 8`,
      which checks every entry starts where it should.
      feature-gas-what-libffi-x86-assembly-needs }
    GasEval(GasSplitItem(rest, 0), v, i, k);
    if (k < 0) and (i >= 0) and (GasSymSec[i] = -2) then
    begin v := v + GasSymVal[i]; i := -1; end;
    if (k < 0) and (i >= 0) and (GasSymSec[i] = GasCur) then
    begin v := v + GasSymVal[i]; i := -1; end;
    if (i >= 0) or (k >= 0) then
      GasError('.org needs a constant, or a label already defined in this section plus a constant: ' + rest);
    if v < GasCurOff then GasError('.org moves backwards');
    { `.org NEW, FILL`: the gap is FILL bytes, not zeros (gas) }
    fill := 0;
    if (GasSplitCount(rest) >= 2) and (GasSplitItem(rest, 1) <> '') then
      fill := GasEvalConst(GasSplitItem(rest, 1));
    GasEmitFill(v - GasCurOff, Integer(fill and $FF));
    Inc(GasSecFrag[GasCur]);
    Exit;
  end;
  if dir = '.macro' then
  begin
    a := GasTrim(rest);
    i := 1;
    while (i <= Length(a)) and GasIsIdChar(a[i]) do Inc(i);
    b := Copy(a, 1, i - 1);
    if b = '' then GasError('.macro needs a name');
    k := GasFindMacro(b);
    if k < 0 then
    begin
      k := GasMacCount;
      Inc(GasMacCount);
      SetLength(GasMacName, GasMacCount);
      SetLength(GasMacParams, GasMacCount);
      SetLength(GasMacBody, GasMacCount);
    end;
    GasMacName[k] := b;
    GasMacParams[k] := GasTrim(Copy(a, i, Length(a) - i + 1));
    GasMacBody[k] := '';
    GasCollect := 1;
    GasCollectNest := 0;
    GasCollectBody := '';
    GasCollectIdx := k;
    Exit;
  end;
  { .irp SYM, V1, V2...: the body once per value, \SYM being it; .irpc SYM,
    CHARS: once per character. Linux's entry code and its <asm/...> asm
    headers. feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  if (dir = '.irp') or (dir = '.irpc') then
  begin
    a := GasTrim(rest);
    i := 1;
    while (i <= Length(a)) and (a[i] <> ',') and (a[i] <> ' ') and (a[i] <> #9) do Inc(i);
    b := Copy(a, 1, i - 1);
    if b = '' then GasError(dir + ' needs a symbol');
    while (i <= Length(a)) and ((a[i] = ',') or (a[i] = ' ') or (a[i] = #9)) do Inc(i);
    t := Copy(a, i, Length(a) - i + 1);
    GasIrpN := 0;
    SetLength(GasIrpVals, 0);
    if dir = '.irpc' then
    begin
      t := GasTrim(t);
      if (Length(t) >= 2) and (t[1] = '"') and (t[Length(t)] = '"') then t := Copy(t, 2, Length(t) - 2);
      SetLength(GasIrpVals, Length(t));
      for n := 1 to Length(t) do GasIrpVals[n - 1] := t[n];
      GasIrpN := Length(t);
    end
    else
    begin
      { values: split at commas, or at blanks when there is no comma }
      n := 1; k := 1;
      if Pos(',', t) > 0 then flags := ',' else flags := ' ';
      while k <= Length(t) + 1 do
      begin
        if (k > Length(t)) or (t[k] = flags[1]) or ((flags = ' ') and (t[k] = #9)) then
        begin
          typ := GasTrim(Copy(t, n, k - n));
          if (typ <> '') or (flags = ',') then
          begin
            SetLength(GasIrpVals, GasIrpN + 1);
            GasIrpVals[GasIrpN] := typ;
            Inc(GasIrpN);
          end;
          n := k + 1;
        end;
        Inc(k);
      end;
    end;
    { no values at all: the body once, with SYM empty, as gas does }
    if (GasIrpN = 0) and (dir = '.irp') then
    begin
      SetLength(GasIrpVals, 1); GasIrpVals[0] := ''; GasIrpN := 1;
    end;
    k := GasMacCount;
    Inc(GasMacCount);
    SetLength(GasMacName, GasMacCount);
    SetLength(GasMacParams, GasMacCount);
    SetLength(GasMacBody, GasMacCount);
    GasMacName[k] := ' irp';   { a name no statement can call }
    GasMacParams[k] := b;
    GasMacBody[k] := '';
    GasCollect := 3;
    GasCollectNest := 0;
    GasCollectBody := '';
    GasCollectIdx := k;
    Exit;
  end;
  if dir = '.rept' then
  begin
    GasReptCount := GasEvalConst(rest);
    GasCollect := 2;
    GasCollectNest := 0;
    GasCollectBody := '';
    Exit;
  end;
  { .purgem NAME: the macro is forgotten, so it may be defined again
    (Linux's asm headers define a macro per use site and purge it) }
  if dir = '.purgem' then
  begin
    k := GasFindMacro(GasTrim(rest));
    if k < 0 then GasError('.purgem of ' + GasTrim(rest) + ', which is not a macro');
    GasMacName[k] := ' purged';
    Exit;
  end;
  { .octa: 16 bytes each, little-endian. A hex literal may be all 128 bits
    (Linux's crypto constants); anything else is a 64-bit value, extended
    by its sign. }
  if dir = '.octa' then
  begin
    n := GasSplitCount(rest);
    for i := 0 to n - 1 do
    begin
      a := GasLower(GasTrim(GasSplitItem(rest, i)));
      if (Length(a) > 18) and (Copy(a, 1, 2) = '0x') then
      begin
        a := Copy(a, 3, Length(a) - 2);
        if Length(a) > 32 then GasError('.octa value wider than 128 bits: ' + rest);
        while Length(a) < 32 do a := '0' + a;
        for k := 16 downto 1 do
          GasEmitByte(GasEvalConst('0x' + Copy(a, 2 * k - 1, 2)));
      end
      else
      begin
        v := GasEvalConst(a);
        GasEmitLE(v, 8);
        if v < 0 then GasEmitLE(-1, 8) else GasEmitLE(0, 8);
      end;
    end;
    Exit;
  end;
  if (dir = '.endm') or (dir = '.endr') then GasError(dir + ' without a matching block');
  GasError('directive ' + dir + ' is not supported');
end;

{ ---- one statement ---- }

{ `.ifc A,B`: A and B as strings, split at the first comma outside quotes,
  blanks around each dropped, quotes taken off }
function GasIfStrEq(const r: AnsiString): Boolean;
var i: Integer; q: Boolean; a, b: AnsiString;
begin
  q := False; i := 1;
  while (i <= Length(r)) and (q or (r[i] <> ',')) do
  begin
    if r[i] = '"' then q := not q;
    Inc(i);
  end;
  a := GasTrim(Copy(r, 1, i - 1));
  b := GasTrim(Copy(r, i + 1, Length(r) - i));
  if (Length(a) >= 2) and (a[1] = '"') and (a[Length(a)] = '"') then a := Copy(a, 2, Length(a) - 2);
  if (Length(b) >= 2) and (b[1] = '"') and (b[Length(b)] = '"') then b := Copy(b, 2, Length(b) - 2);
  Result := a = b;
end;

function GasIfLine(const s: AnsiString): Boolean;
var lw, w, rest: AnsiString; i, k: Integer; curOn, cond: Boolean;
begin
  Result := False;
  lw := GasLower(s);
  i := 2;
  while (i <= Length(lw)) and GasIsIdChar(lw[i]) do Inc(i);
  w := Copy(lw, 1, i - 1);
  if not ((w = '.if') or (w = '.ifeq') or (w = '.ifne') or (w = '.ifdef') or (w = '.ifndef') or
          (w = '.ifc') or (w = '.ifnc') or (w = '.ifeqs') or (w = '.ifnes') or
          (w = '.ifb') or (w = '.ifnb') or (w = '.ifge') or (w = '.ifgt') or
          (w = '.ifle') or (w = '.iflt') or
          (w = '.else') or (w = '.elseif') or (w = '.endif')) then Exit;
  Result := True;
  rest := GasTrim(Copy(s, i, Length(s) - i + 1));
  curOn := (GasIfN = 0) or GasIfOn[GasIfN - 1];
  if w = '.endif' then
  begin
    if GasIfN = 0 then GasError('.endif without .if');
    Dec(GasIfN);
    Exit;
  end;
  if w = '.else' then
  begin
    if GasIfN = 0 then GasError('.else without .if');
    k := GasIfN - 1;
    GasIfOn[k] := GasIfParent[k] and not GasIfTaken[k];
    GasIfTaken[k] := True;
    Exit;
  end;
  if w = '.elseif' then
  begin
    if GasIfN = 0 then GasError('.elseif without .if');
    k := GasIfN - 1;
    if GasIfParent[k] and not GasIfTaken[k] then
    begin
      GasIfOn[k] := GasEvalConst(rest) <> 0;
      if GasIfOn[k] then GasIfTaken[k] := True;
    end
    else GasIfOn[k] := False;
    Exit;
  end;
  if GasIfN > High(GasIfOn) then GasError('.if nested too deeply');
  cond := False;
  if curOn then
  begin
    if (w = '.ifdef') or (w = '.ifndef') then
    begin
      k := GasSymHead[GasHashName(rest)];
      while (k >= 0) and (GasSymName[k] <> rest) do k := GasSymNext[k];
      cond := (k >= 0) and (GasSymSec[k] <> -1);
      if w = '.ifndef' then cond := not cond;
    end
    { .ifc A,B / .ifnc: the two strings, each quoted or not, compared
      exactly (Linux's macros: `.ifc \reg,%rax`); .ifeqs/.ifnes the
      quoted spelling. .ifb/.ifnb: the operand blank or not.
      feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
    else if (w = '.ifc') or (w = '.ifnc') or (w = '.ifeqs') or (w = '.ifnes') then
    begin
      cond := GasIfStrEq(rest);
      if (w = '.ifnc') or (w = '.ifnes') then cond := not cond;
    end
    else if w = '.ifb' then cond := rest = ''
    else if w = '.ifnb' then cond := rest <> ''
    else if w = '.ifge' then cond := GasEvalConst(rest) >= 0
    else if w = '.ifgt' then cond := GasEvalConst(rest) > 0
    else if w = '.ifle' then cond := GasEvalConst(rest) <= 0
    else if w = '.iflt' then cond := GasEvalConst(rest) < 0
    else if w = '.ifeq' then cond := GasEvalConst(rest) = 0
    else cond := GasEvalConst(rest) <> 0;
  end;
  GasIfParent[GasIfN] := curOn;
  GasIfOn[GasIfN] := curOn and cond;
  GasIfTaken[GasIfN] := curOn and cond;
  Inc(GasIfN);
end;

procedure GasLineStmt(const stmtIn: AnsiString);
var s, w, rest, d: AnsiString; i, st, k: Integer; c: Int64; p, m: Integer; lw: AnsiString;
    vals: array of AnsiString;
begin
  s := GasTrim(stmtIn);
  { collecting a .macro / .rept body: everything up to its end, raw }
  if GasCollect <> 0 then
  begin
    lw := GasLower(s);
    i := 1;
    while (i <= Length(lw)) and GasIsIdChar(lw[i]) do Inc(i);
    w := Copy(lw, 1, i - 1);
    if (w = '.macro') or (w = '.rept') or (w = '.irp') or (w = '.irpc') then Inc(GasCollectNest)
    else if ((w = '.endm') or (w = '.endr')) and (GasCollectNest > 0) then Dec(GasCollectNest)
    else if (GasCollect = 1) and (w = '.endm') then
    begin
      GasMacBody[GasCollectIdx] := GasCollectBody;
      GasCollect := 0;
      Exit;
    end
    else if (GasCollect = 3) and (w = '.endr') then
    begin
      GasCollect := 0;
      k := GasCollectIdx;
      GasMacBody[k] := GasCollectBody;
      { the values first: a nested .irp in the body sets them again }
      SetLength(vals, GasIrpN);
      for i := 0 to GasIrpN - 1 do vals[i] := GasIrpVals[i];
      for i := 0 to Length(vals) - 1 do GasExpandMacro(k, '"' + vals[i] + '"');
      Exit;
    end
    else if (GasCollect = 2) and (w = '.endr') then
    begin
      GasCollect := 0;
      d := GasCollectBody;
      { a local count: a .rept in the body sets GasReptCount again }
      c := GasReptCount;
      while c > 0 do
      begin
        st := 1;
        for i := 1 to Length(d) + 1 do
          if (i > Length(d)) or (d[i] = #10) then
          begin
            GasRunLine(Copy(d, st, i - st));
            st := i + 1;
          end;
        Dec(c);
      end;
      Exit;
    end;
    GasCollectBody := GasCollectBody + stmtIn + #10;
    Exit;
  end;
  if s = '' then Exit;
  if (s[1] = '.') and GasIfLine(s) then Exit;
  if (GasIfN > 0) and not GasIfOn[GasIfN - 1] then Exit;
  { labels: `name:` / `N:`, any number of them }
  while True do
  begin
    i := 1;
    while (i <= Length(s)) and GasIsIdChar(s[i]) do Inc(i);
    { a local label with blanks before its colon, `0 :` (Linux's idtentry.h
      irq_entries_start, through the preprocessor) }
    if (i > 1) and GasIsDigit(s[1]) and (i <= Length(s)) and ((s[i] = ' ') or (s[i] = #9)) then
    begin
      st := i;
      while (st <= Length(s)) and ((s[st] = ' ') or (s[st] = #9)) do Inc(st);
      if (st <= Length(s)) and (s[st] = ':') then
      begin
        w := Copy(s, 1, i - 1);
        Delete(s, i, st - i);
      end;
    end;
    if (i > 1) and (i <= Length(s)) and (s[i] = ':') then
    begin
      w := Copy(s, 1, i - 1);
      if GasIsDigit(w[1]) then
      begin
        k := 0;
        for st := 1 to Length(w) do
        begin
          if not GasIsDigit(w[st]) then GasError('a label may not start with a digit: ' + w);
          k := k * 10 + Ord(w[st]) - 48;
        end;
        GasDefineNum(k);
      end
      else
        GasDefine(GasSym(w));
      s := GasTrim(Copy(s, i + 1, Length(s) - i));
      if s = '' then Exit;
    end
    else Break;
  end;
  { name = expr }
  i := 1;
  while (i <= Length(s)) and GasIsIdChar(s[i]) do Inc(i);
  w := Copy(s, 1, i - 1);
  rest := GasTrim(Copy(s, i, Length(s) - i + 1));
  { `. = expr` moves the location counter, as .org (Linux's
    relocate_kernel_64.S lays out its exception vectors so); it was taken
    for an equate and made a symbol named `.`. feature-nodisx-linux-recipe }
  if (w = '.') and (rest <> '') and (rest[1] = '=') and ((Length(rest) < 2) or (rest[2] <> '=')) then
  begin
    GasDirective('.org', GasTrim(Copy(rest, 2, Length(rest) - 1)));
    Exit;
  end;
  if (w <> '') and (rest <> '') and (rest[1] = '=') and ((Length(rest) < 2) or (rest[2] <> '=')) then
  begin
    d := GasTrim(Copy(rest, 2, Length(rest) - 1));
    k := -1;
    if (d <> '') and (d[1] = '%') then k := -2 else if GasAlN > 0 then k := GasAlFind(d);
    if k <> -1 then
    begin
      if k >= 0 then d := GasAlReg[k];
      k := GasAlFind(w);
      if k < 0 then
      begin
        k := GasAlN;
        Inc(GasAlN);
        if GasAlN > Length(GasAlName) then
        begin
          SetLength(GasAlName, GasAlN + 16);
          SetLength(GasAlReg, GasAlN + 16);
        end;
        GasAlName[k] := w;
      end;
      GasAlReg[k] := d;
      Exit;
    end;
    GasEval(Copy(rest, 2, Length(rest) - 1), c, p, m);
    k := GasSym(w);
    if (p < 0) and (m < 0) then
    begin
      GasSymSec[k] := -2;
      GasSymVal[k] := c;
    end
    else if (m < 0) and (p >= 0) and (GasSymSec[p] >= 0) then
    begin
      GasSymSec[k] := GasSymSec[p];
      GasSymVal[k] := GasSymVal[p] + c;
      if p <> k then GasSymAlias[k] := p;
    end
    else if GasSymSec[k] = -3 then
      GasError('redefining an equate whose value is not known yet: ' + s)
    else
    begin
      { a label not defined yet, or a difference of labels: gas keeps the
        expression and works it out where it is used. libffi's unix64.S
        writes its .eh_frame lengths as `.set .Lset0, .LECIE-.LSCIE` before
        .LECIE exists. Only a fixup (data) may use it; GasResolve folds it.
        feature-gas-what-libffi-x86-assembly-needs }
      GasSymSec[k] := -3;
      GasSymVal[k] := c;
      GasSymEqP[k] := p;
      GasSymEqM[k] := m;
    end;
    Exit;
  end;
  if w = '' then GasError('cannot read: ' + s);
  if w[1] = '.' then begin GasDirective(w, rest); Exit; end;
  k := GasFindMacro(w);
  if k >= 0 then begin GasExpandMacro(k, rest); Exit; end;
{$ifndef PXX_NO_AARCH64}
  if GasA64 then begin GasA64Instr(w, rest); Exit; end;
{$endif}
  if GasAlN > 0 then rest := GasAlApply(rest);
  { `(% rip)`, a blank after the % (nospec-branch.h through __stringify);
    only this spelling, as a blank after % may be the modulo operator }
  while Pos('(% rip)', rest) > 0 do
  begin
    i := Pos('(% rip)', rest);
    Delete(rest, i + 2, 1);
  end;
  GasInstr(w, rest);
end;

{ ---- the source text ---- }

{ Strip comments: # to end of line (gas's x86 comment character) and /* */,
  outside strings; split at ; and newlines. Each statement keeps its line. }
procedure GasProcessText(const src: AnsiString);
var i, n: Integer; inStr, inBlock: Boolean; cur: AnsiString; ch: Char;
begin
  n := Length(src);
  GasLineNo := 1;
  cur := '';
  inStr := False; inBlock := False;
  i := 1;
  while i <= n do
  begin
    ch := src[i];
    if inBlock then
    begin
      if (ch = '*') and (i < n) and (src[i + 1] = '/') then begin inBlock := False; Inc(i); end
      else if ch = #10 then
      begin
        GasLineStmt(cur); cur := ''; Inc(GasLineNo);
      end;
      Inc(i);
      Continue;
    end;
    if inStr then
    begin
      cur := cur + ch;
      if (ch = '\') and (i < n) then begin cur := cur + src[i + 1]; Inc(i); end
      else if ch = '"' then inStr := False;
      Inc(i);
      Continue;
    end;
    if ch = '"' then begin inStr := True; cur := cur + ch; Inc(i); Continue; end;
    if (ch = '/') and (i < n) and (src[i + 1] = '*') then begin inBlock := True; i := i + 2; Continue; end;
    if GasA64 and (ch = '/') and (i < n) and (src[i + 1] = '/') then
    begin
      while (i <= n) and (src[i] <> #10) do Inc(i);
      Continue;
    end;
    if (ch = '#') and ((not GasA64) or (GasTrim(cur) = '')) then
    begin
      { a comment to the end of the line (also cpp's `# 12 "file"` markers) }
      while (i <= n) and (src[i] <> #10) do Inc(i);
      Continue;
    end;
    if (ch = ';') or (ch = #10) then
    begin
      GasLineStmt(cur);
      cur := '';
      if ch = #10 then Inc(GasLineNo);
      Inc(i);
      Continue;
    end;
    cur := cur + ch;
    Inc(i);
  end;
  GasLineStmt(cur);
  if GasCollect = 1 then GasError('.macro without .endm');
  if GasCollect = 2 then GasError('.rept without .endr');
  if GasCollect = 3 then GasError('.irp without .endr');
end;

{ ---- fixups -> patches and relocations ---- }

var
  GasRelSec, GasRelType, GasRelSym: array of Integer;
  GasRelOff, GasRelAdd: array of Int64;
  GasRelCount: Integer;

procedure GasAddRel(sec: Integer; off: Int64; typ, sym: Integer; add: Int64);
var k, cap: Integer;
begin
  k := GasRelCount;
  Inc(GasRelCount);
  if GasRelCount > Length(GasRelSec) then
  begin
    cap := 2 * Length(GasRelSec);   { by doubling, as GasAddFix }
    if cap < 256 then cap := 256;
    SetLength(GasRelSec, cap);
    SetLength(GasRelType, cap);
    SetLength(GasRelSym, cap);
    SetLength(GasRelOff, cap);
    SetLength(GasRelAdd, cap);
  end;
  GasRelSec[k] := sec;
  GasRelOff[k] := off;
  GasRelType[k] := typ;
  GasRelSym[k] := sym;
  GasRelAdd[k] := add;
end;

{ The symbol a relocation names: a global or undefined symbol by itself, a
  local one through its SECTION (encoded as -(section+1)) plus its offset. }
procedure GasRelTarget(p: Integer; var sym: Integer; var add: Int64);
begin
  if (GasSymSec[p] >= 0) and not GasSymGlobal[p] then
  begin
    sym := -(GasSymSec[p] + 1);
    add := add + GasSymVal[p];
  end
  else
  begin
    sym := p;
    GasSymUsed[p] := True;
  end;
end;

{$ifndef PXX_NO_AARCH64}
{ an aarch64 fixup: the field patched when the target is a local label of
  this section (branches, adr, ldr literal), else a RELA relocation }
procedure GasA64Resolve(i: Integer; c: Int64; p: Integer);
var k, sym, typ, bits, shift, j: Integer; d, add, w, mask: Int64;
begin
  k := GasFixKind[i];
  if (k <= GFK_A64_LD19) and (p >= 0) and (GasSymSec[p] = GasFixSec[i]) and
     not GasSymWeak[p] and not GasSymGlobal[p] then
  begin
    d := GasSymVal[p] + c - GasFixPos[i];
    w := 0;
    for j := 0 to 3 do w := w or (Int64(Ord(GasSecData[GasFixSec[i]][Integer(GasFixPos[i]) + 1 + j])) shl (8 * j));
    if k = GFK_A64_ADR then
    begin
      if (d < -(Int64(1) shl 20)) or (d >= (Int64(1) shl 20)) then GasError('adr: the label is out of range');
      w := w or ((d and 3) shl 29) or (((d shr 2) and $7FFFF) shl 5);
    end
    else
    begin
      if (d and 3) <> 0 then GasError('a branch to a label that is not on a word');
      d := d div 4;
      case k of
        GFK_A64_B26, GFK_A64_CALL26: begin bits := 26; shift := 0; end;
        GFK_A64_B14: begin bits := 14; shift := 5; end;
      else begin bits := 19; shift := 5; end;
      end;
      if (d < -(Int64(1) shl (bits - 1))) or (d >= (Int64(1) shl (bits - 1))) then
        GasError('a branch out of range');
      mask := (Int64(1) shl bits) - 1;
      w := w or ((d and mask) shl shift);
    end;
    GasPatch(GasFixSec[i], GasFixPos[i], w, 4);
    Exit;
  end;
  if p < 0 then GasError('an aarch64 address operand that is a constant: not supported');
  add := c;
  GasRelTarget(p, sym, add);
  case k of
    GFK_A64_B26: typ := 282;
    GFK_A64_CALL26: typ := 283;
    GFK_A64_B19: typ := 280;
    GFK_A64_B14: typ := 279;
    GFK_A64_ADR: typ := 274;
    GFK_A64_LD19: typ := 273;
    GFK_A64_ADRP: typ := 275;
    GFK_A64_ADDLO: typ := 277;
    GFK_A64_LDST8: typ := 278;
    GFK_A64_LDST16: typ := 284;
    GFK_A64_LDST32: typ := 285;
    GFK_A64_LDST64: typ := 286;
  else typ := 299;
  end;
  GasAddRel(GasFixSec[i], GasFixPos[i], typ, sym, add);
end;
{$endif}

procedure GasResolve;
var i, p, m, sym, typ: Integer; c, d, add: Int64;
begin
  for i := 0 to GasFixCount - 1 do
  begin
    GasLineNo := GasFixLine[i];
    c := GasFixC[i]; p := GasFixP[i]; m := GasFixM[i];
    sym := 0;
    while (p >= 0) and (GasSymSec[p] = -3) do
    begin
      if (m >= 0) and (GasSymEqM[p] >= 0) then
        GasError('''' + GasSymName[p] + ''' (a difference) used in another difference');
      Inc(sym);
      if sym > 16 then GasError('equates refer to each other: ' + GasSymName[p]);
      c := c + GasSymVal[p];
      if GasSymEqM[p] >= 0 then m := GasSymEqM[p];
      p := GasSymEqP[p];
    end;
    if (m >= 0) and (GasSymSec[m] = -3) then
      GasError('subtracting ''' + GasSymName[m] + ''', an equate not known where it is defined');
    if (p >= 0) and (GasSymSec[p] = -2) then begin c := c + GasSymVal[p]; p := -1; end;
    if (m >= 0) and (GasSymSec[m] = -2) then begin c := c - GasSymVal[m]; m := -1; end;
    if m >= 0 then
    begin
      if GasSymSec[m] < 0 then GasError('''' + GasSymName[m] + ''' is subtracted but never defined');
      if (p >= 0) and (GasSymSec[p] = GasSymSec[m]) then
      begin
        c := c + GasSymVal[p] - GasSymVal[m];
        p := -1; m := -1;
      end
      else if (p < 0) and ((GasFixKind[i] = GFK_PC) or (GasFixKind[i] = GFK_PLT)) and (GasSymSec[m] = GasFixSec[i]) then
        GasError('a pc-relative value minus a symbol is not supported')
      else if (p >= 0) and ((GasFixKind[i] = GFK_ABS) or ((GasFixKind[i] = GFK_ABS32S) and (GasFixSize[i] = 4))) and
              (GasSymSec[m] = GasFixSec[i]) and ((GasFixSize[i] = 4) or (GasFixSize[i] = 8) or
              (not GasA64 and ((GasFixSize[i] = 1) or (GasFixSize[i] = 2)))) then
      begin
        { an instruction's imm32 or displacement too: `subl $(_end -
          startup_32), %ebx` and `leaq (boot_stack_end - startup_32)(%rbx)`
          in Linux's compressed/head_64.S, R_X86_64_PC32 as gas writes it }
        { `.long X - .`, X elsewhere: the subtrahend is in the section the
          value is written to, so it is pc-relative, R_X86_64_PC32 / PC64
          (S + A - P) with A = c + P - m, as gas writes it. libffi's
          unix64.S hand-written .eh_frame: PCREL(X) = X - .
          feature-gas-what-libffi-x86-assembly-needs }
        add := c + GasFixPos[i] - GasSymVal[m];
        GasRelTarget(p, sym, add);
        if GasFixSize[i] = 8 then typ := 24 else typ := 2;
        { `.byte start_of_setup-1f` in Linux's boot/header.S: PC8 (PC16 for a word) }
        if GasFixSize[i] = 1 then typ := 15 else if GasFixSize[i] = 2 then typ := 13;
        if GasA64 then begin if GasFixSize[i] = 8 then typ := 260 else typ := 261; end;   { PREL64 / PREL32 }
        GasAddRel(GasFixSec[i], GasFixPos[i], typ, sym, add);
        Continue;
      end
      else
        GasError('a difference of symbols in different sections cannot be relocated');
    end;
    if (p >= 0) and (GasSymSec[p] = -1) and GasSymHidden[p] then
      GasError(GasSymName[p] + ': no label follows the reference');
    if (GasFixKind[i] = GFK_ULEB4) or (GasFixKind[i] = GFK_SLEB4) then
    begin
      if p >= 0 then
        GasError('.uleb128/.sleb128 of a value that is not a constant or a difference in one section');
      if (GasFixKind[i] = GFK_ULEB4) and ((c < 0) or (c >= (Int64(1) shl 28))) then
        GasError('.uleb128 value ' + AIntToStr(c) + ' does not fit its four bytes');
      if (GasFixKind[i] = GFK_SLEB4) and ((c < -(Int64(1) shl 27)) or (c >= (Int64(1) shl 27))) then
        GasError('.sleb128 value ' + AIntToStr(c) + ' does not fit its four bytes');
      GasPatch(GasFixSec[i], GasFixPos[i],
               ((c and $7F) or $80) or ((((c shr 7) and $7F) or $80) shl 8) or
               ((((c shr 14) and $7F) or $80) shl 16) or (((c shr 21) and $7F) shl 24), 4);
      Continue;
    end;
{$ifndef PXX_NO_AARCH64}
    if GasFixKind[i] >= GFK_A64_B26 then
    begin
      GasA64Resolve(i, c, p);
      Continue;
    end;
{$endif}
    if GasFixKind[i] = GFK_GOTPC32 then
    begin
      GasSymUsed[p] := True;
      GasAddRel(GasFixSec[i], GasFixPos[i], 1010, p, c);
      Continue;
    end;
    if GasFixKind[i] = GFK_GOTOFF then
    begin
      { the offset from the GOT, which only the linker knows: always a
        relocation, R_386_GOTOFF (an i386 object only, as gas: x86-64 has
        no 32-bit GOTOFF) -- 1009 here, made 9 by GasRelTo386 }
      if not GasElf32 then GasError('@GOTOFF in a 32-bit field needs an i386 object (--32)');
      GasSymUsed[p] := True;
      GasAddRel(GasFixSec[i], GasFixPos[i], 1009, p, c);
      Continue;
    end;
    if GasFixKind[i] = GFK_GOTPC then
    begin
      { always a relocation against the symbol itself: R_X86_64_REX_GOTPCRELX
        (42) with REX, GOTPCRELX (41) without, on mov call jmp test and the
        ALU ops (gas's set); GOTPCREL (9) on anything else -- what gas writes, and what pxx --link relaxes }
      add := c - (GasFixEnd[i] - GasFixPos[i]);
      sym := p;
      GasSymUsed[p] := True;
      typ := 9;
      if (GasFixPos[i] >= 2) and (Ord(GasSecData[GasFixSec[i]][GasFixPos[i] - 1]) in
          [$8B, $FF, $85, $03, $0B, $13, $1B, $23, $2B, $33, $3B]) then
      begin
        typ := 41;
        if (GasFixPos[i] >= 3) and ((Ord(GasSecData[GasFixSec[i]][GasFixPos[i] - 2]) and $F0) = $40) then
          typ := 42;
      end;
      GasAddRel(GasFixSec[i], GasFixPos[i], typ, sym, add);
      Continue;
    end;
    case GasFixKind[i] of
      GFK_PC, GFK_PLT, GFK_PC8:
        begin
          if p < 0 then
          begin
            if GasFixKind[i] = GFK_PC then
            begin
              GasPatch(GasFixSec[i], GasFixPos[i], c, 4);
              Continue;
            end;
            GasError('a branch to an absolute address');
          end;
          if GasFixBr[i] >= 0 then
          begin
            if (GasSymSec[p] = GasFixSec[i]) and not GasSymWeak[p] then
              d := GasSymVal[p] + c - GasFixEnd[i]
            else
              d := 1000;
            if (d < -128) or (d > 127) then
            begin
              GasBrLong[GasFixBr[i]] := True;
              GasBrGrew := True;
            end
            else
              GasPatch(GasFixSec[i], GasFixPos[i], d, 1);
            Continue;
          end;
          { a call or a rip operand naming a GLOBAL symbol keeps its
            relocation even in its own section (gas: the symbol may be
            preempted); a relaxed jmp/jcc and a local label are resolved.
            feature-gas-i386-objects }
          if (GasSymSec[p] = GasFixSec[i]) and not GasSymWeak[p] and
             not ((GasFixBr[i] = GAS_FIX_CALL) and GasSymGlobal[p]) then
          begin
            d := GasSymVal[p] + c - GasFixEnd[i];
            if GasFixSize[i] = 1 then
            begin
              if (d < -128) or (d > 127) then GasError('a rel8 branch (loop/jecxz) out of range: ' + AIntToStr(d));
            end
            else if GasFixSize[i] = 2 then
            begin
              if (d < -32768) or (d > 32767) then GasError('a .code16 rel16 branch out of range: ' + AIntToStr(d));
            end
            else if (d < -2147483648) or (d > 2147483647) then GasError('a branch out of range');
            GasPatch(GasFixSec[i], GasFixPos[i], d, GasFixSize[i]);
            Continue;
          end;
          if GasFixSize[i] = 1 then GasError('loop/jecxz reach only a label in the same section');
          add := c - (GasFixEnd[i] - GasFixPos[i]);
          GasRelTarget(p, sym, add);
          { PLT32 only for a symbol that may live elsewhere (global, weak
            or undefined); a branch to a local symbol of another section
            is PC32, as gas has it (Linux's head_64.S calling verify_cpu).
            feature-nodisx-linux-recipe }
          if (GasFixKind[i] = GFK_PLT) and (GasSymGlobal[p] or GasSymWeak[p] or (GasSymSec[p] = -1)) then typ := 4
          else typ := 2;
          if GasFixSize[i] = 2 then typ := 13;   { R_X86_64_PC16: a .code16 branch }
          GasAddRel(GasFixSec[i], GasFixPos[i], typ, sym, add);
        end;
    else
      begin
        if p < 0 then
        begin
          if (GasFixSize[i] = 2) and ((c < -32768) or (c > 65535)) then
            GasError('value ' + AIntToStr(c) + ' does not fit in 16 bits (a .code16 address or a .word)');
          GasPatch(GasFixSec[i], GasFixPos[i], c, GasFixSize[i]);
          Continue;
        end;
        add := c;
        GasRelTarget(p, sym, add);
        case GasFixSize[i] of
          8: typ := 1;
          4: if GasFixKind[i] = GFK_ABS32S then typ := 11 else typ := 10;
          2: typ := 12;
        else typ := 14;
        end;
        if GasA64 then
          case GasFixSize[i] of
            8: typ := 257;   { R_AARCH64_ABS64 }
            4: typ := 258;   { ABS32 }
            2: typ := 259;   { ABS16 }
          else GasError('a one-byte address on aarch64');
          end;
        GasAddRel(GasFixSec[i], GasFixPos[i], typ, sym, add);
      end;
    end;
  end;
end;

{ ---- the object file ---- }

procedure GasPut(v: Int64; n: Integer);
var i: Integer;
begin
  if GasOutLen + n > Length(GasOut) then SetLength(GasOut, (GasOutLen + n) * 2 + 4096);
  for i := 0 to n - 1 do
  begin
    GasOut[GasOutLen] := Byte((v shr (8 * i)) and $FF);
    Inc(GasOutLen);
  end;
end;

procedure GasPutStr(const s: AnsiString);
var i: Integer;
begin
  for i := 1 to Length(s) do GasPut(Ord(s[i]), 1);
end;

procedure GasPadTo(a: Integer);
begin
  while (GasOutLen mod a) <> 0 do GasPut(0, 1);
end;

procedure GasPutAt(off: Integer; v: Int64; n: Integer);
var i: Integer;
begin
  for i := 0 to n - 1 do GasOut[off + i] := Byte((v shr (8 * i)) and $FF);
end;

{ ELF word size, symbol entry and section header: the writer's only class
  differences besides REL vs RELA. feature-gas-i386-objects }
function GasW: Integer;
begin
  if GasElf32 then GasW := 4 else GasW := 8;
end;

function GasSymEnt: Integer;
begin
  if GasElf32 then GasSymEnt := 16 else GasSymEnt := 24;
end;

procedure GasPutSym(name, info, shndx: Integer; value: Int64);
begin
  GasPut(name, 4);
  if GasElf32 then
  begin
    GasPut(value, 4); GasPut(0, 4); GasPut(info, 1); GasPut(0, 1); GasPut(shndx, 2);
  end
  else
  begin
    GasPut(info, 1); GasPut(0, 1); GasPut(shndx, 2); GasPut(value, 8); GasPut(0, 8);
  end;
end;

{ a symbol with its st_size: a COMMON one (SHN_COMMON, value = alignment) }
procedure GasPutSymSz(name, info, shndx: Integer; value, size: Int64);
begin
  GasPut(name, 4);
  if GasElf32 then
  begin
    GasPut(value, 4); GasPut(size, 4); GasPut(info, 1); GasPut(0, 1); GasPut(shndx, 2);
  end
  else
  begin
    GasPut(info, 1); GasPut(0, 1); GasPut(shndx, 2); GasPut(value, 8); GasPut(size, 8);
  end;
end;

procedure GasPutShdr(name, typ: Integer; flags, off, size: Int64; link, info: Integer; align, entsize: Int64);
begin
  GasPut(name, 4); GasPut(typ, 4); GasPut(flags, GasW);
  GasPut(0, GasW); GasPut(off, GasW); GasPut(size, GasW);
  GasPut(link, 4); GasPut(info, 4); GasPut(align, GasW); GasPut(entsize, GasW);
end;

{ i386 relocations: the x86-64 type each fixup chose, mapped to gas --32's,
  with the addend written into the section bytes (REL keeps it there). A
  `call` gets R_386_PC32 as gas writes it without @PLT. }
procedure GasRelTo386;
var i, w, t, k: Integer; v: Int64;
begin
  for i := 0 to GasRelCount - 1 do
  begin
    case GasRelType[i] of
      2, 4: begin t := 2; w := 4; end;     { R_386_PC32 }
      10: begin t := 1; w := 4; end;       { R_386_32 }
      11: begin
            { a sign-extended 32-bit absolute: 64-bit code in an i386 object, which i386 cannot hold }
            GasError('a sign-extended 32-bit address in 64-bit code in an i386 object (as gas: R_X86_64_32S cannot be represented) in ' + GasSecName[GasRelSec[i]]);
            t := 0; w := 0;
          end;
      12: begin t := 20; w := 2; end;      { R_386_16 }
      13: begin t := 21; w := 2; end;      { R_386_PC16 }
      15: begin t := 23; w := 1; end;      { R_386_PC8 }
      1009: begin t := 9; w := 4; end;     { R_386_GOTOFF (GFK_GOTOFF) }
      1010: begin t := 10; w := 4; end;    { R_386_GOTPC (GFK_GOTPC32) }
      14: begin t := 22; w := 1; end;      { R_386_8 }
    else
      begin
        GasError('a relocation an i386 object cannot hold (x86-64 type ' + AIntToStr(GasRelType[i])
                 + ', a 64-bit address) in ' + GasSecName[GasRelSec[i]]);
        t := 0; w := 0;
      end;
    end;
    GasRelType[i] := t;
    v := GasRelAdd[i];
    if GasSecType[GasRelSec[i]] = 8 then GasError('a relocation in a @nobits section');
    for k := 0 to w - 1 do
      GasSecData[GasRelSec[i]][GasRelOff[i] + 1 + k] := Chr((v shr (8 * k)) and $FF);
  end;
end;

procedure GasWriteObject(const path: AnsiString);
var
  i, j, k, nSec, nRelSec, shIdx, symTabIdx, strTabIdx, shstrIdx, firstGlobal, nSyms: Integer;
  strtab, shstr: AnsiString;
  secOff, relOff, relCnt: array of Integer;
  secNameOff, relNameOff, relShIdx: array of Integer;
  symOff, strOff, shstrOff, shOff, symNameOff, bind, typ, shndx: Integer;
  strDataOff, shstrDataOff: Integer;
  symtabNames: array of Integer;
begin
  nSec := GasSecCount;
  { a deferred equate (`.set NAME, SYM` before SYM is defined) is a symbol
    of the object too: SYM's section and value plus the offset, or a
    constant from a difference in one section. It was left out of the
    symbol table, so a global alias written above its label vanished
    (an undefined reference at link time). An equate of an equate settles
    in later rounds. feature-nodisx-linux-recipe }
  for k := 1 to 8 do
    for i := 0 to GasSymCount - 1 do
      if GasSymSec[i] = -3 then
      begin
        j := GasSymEqP[i];
        shndx := GasSymEqM[i];
        if (j >= 0) and (GasSymSec[j] >= 0) and (shndx < 0) then
        begin
          GasSymSec[i] := GasSymSec[j];
          GasSymVal[i] := GasSymVal[j] + GasSymVal[i];
          if j <> i then GasSymAlias[i] := j;
        end
        else if (j >= 0) and (shndx >= 0) and (GasSymSec[j] >= 0) and (GasSymSec[j] = GasSymSec[shndx]) then
        begin
          GasSymSec[i] := -2;
          GasSymVal[i] := GasSymVal[i] + GasSymVal[j] - GasSymVal[shndx];
        end
        else if (j >= 0) and (shndx >= 0) and (GasSymSec[j] = -2) and (GasSymSec[shndx] = -2) then
        begin
          GasSymSec[i] := -2;
          GasSymVal[i] := GasSymVal[i] + GasSymVal[j] - GasSymVal[shndx];
        end
        else if (j >= 0) and (shndx < 0) and (GasSymSec[j] = -2) then
        begin
          GasSymSec[i] := -2;
          GasSymVal[i] := GasSymVal[i] + GasSymVal[j];
        end;
      end;
  { an alias takes its symbol's type and size where it has none (its
    symbol's .type and .size may come after the alias) }
  for i := 0 to GasSymCount - 1 do
  begin
    j := GasSymAlias[i];
    k := 0;
    while (j >= 0) and (GasSymAlias[j] >= 0) and (k < 16) do begin j := GasSymAlias[j]; Inc(k); end;
    if j >= 0 then
    begin
      if GasSymType[i] = 0 then GasSymType[i] := GasSymType[j];
      if GasSymSz[i] = 0 then GasSymSz[i] := GasSymSz[j];
    end;
  end;
  SetLength(secOff, nSec);
  SetLength(relOff, nSec);
  SetLength(relCnt, nSec);
  SetLength(secNameOff, nSec);
  SetLength(relNameOff, nSec);
  SetLength(relShIdx, nSec);
  for k := 0 to nSec - 1 do relCnt[k] := 0;
  for i := 0 to GasRelCount - 1 do Inc(relCnt[GasRelSec[i]]);
  if GasElf32 then GasRelTo386;
  { section header indices: 1..nSec user sections, then one .rela per user
    section that has relocations, then .symtab .strtab .shstrtab }
  shIdx := nSec + 1;
  nRelSec := 0;
  for k := 0 to nSec - 1 do
    if relCnt[k] > 0 then
    begin
      relShIdx[k] := shIdx;
      Inc(shIdx);
      Inc(nRelSec);
    end
    else relShIdx[k] := 0;
  symTabIdx := shIdx; strTabIdx := shIdx + 1; shstrIdx := shIdx + 2;

  { symbol order: null, a section symbol per section, named locals, then globals }
  strtab := #0;
  nSyms := 1 + nSec;
  for i := 0 to GasSymCount - 1 do
  begin
    GasSymOut[i] := -1;
    if GasSymHidden[i] or (GasSymSec[i] < -2) then Continue;
    { a defined local named .L... stays out of the table, as GNU as keeps it
      out: relocations reach locals through their section (GasRelTarget), so
      nothing refers to its entry, and gcc writes one per branch target --
      300k of them in gcc 4.8.5's insn-recog.s }
    if ((GasSymSec[i] >= 0) or (GasSymSec[i] = -2)) and not GasSymGlobal[i]
       and not ((Length(GasSymName[i]) >= 2) and (GasSymName[i][1] = '.') and (GasSymName[i][2] = 'L')) then
    begin
      GasSymOut[i] := nSyms;
      Inc(nSyms);
    end;
  end;
  firstGlobal := nSyms;
  for i := 0 to GasSymCount - 1 do
  begin
    { a global constant (`.globl z_input_len; z_input_len = 631340`, Linux's
      mkpiggy output) is an absolute symbol, as gas writes it }
    if GasSymHidden[i] or (GasSymSec[i] < -2) or ((GasSymSec[i] = -2) and not GasSymGlobal[i]) then Continue;
    if GasSymGlobal[i] or ((GasSymSec[i] = -1) and GasSymUsed[i]) then
    begin
      GasSymOut[i] := nSyms;
      Inc(nSyms);
    end;
  end;
  { sized once, then filled: `strtab := strtab + name + #0` made two copies
    of the whole table per symbol, each a little longer than every block
    freed before it, so none was reused -- quadratic in bytes AND in the
    allocator's first-fit walk. 20k labels cost 1 GB; gcc 4.8.5's
    insn-recog.s went past 20 GB. }
  SetLength(symtabNames, GasSymCount);
  j := 1;
  for i := 0 to GasSymCount - 1 do
    if GasSymOut[i] >= 0 then j := j + Length(GasSymName[i]) + 1;
  SetLength(strtab, j);
  j := 1;                                   { bytes used; strtab[1] is the leading #0 }
  for i := 0 to GasSymCount - 1 do
    if GasSymOut[i] >= 0 then
    begin
      symtabNames[i] := j;
      if Length(GasSymName[i]) > 0 then
        Move(GasSymName[i][1], strtab[j + 1], Length(GasSymName[i]));
      j := j + Length(GasSymName[i]);
      strtab[j + 1] := #0;
      j := j + 1;
    end;

  shstr := #0;
  for k := 0 to nSec - 1 do
  begin
    secNameOff[k] := Length(shstr);
    shstr := shstr + GasSecName[k] + #0;
  end;
  for k := 0 to nSec - 1 do
    if relCnt[k] > 0 then
    begin
      relNameOff[k] := Length(shstr);
      if GasElf32 then shstr := shstr + '.rel' + GasSecName[k] + #0
      else shstr := shstr + '.rela' + GasSecName[k] + #0;
    end;
  symNameOff := Length(shstr); shstr := shstr + '.symtab' + #0;
  strOff := Length(shstr); shstr := shstr + '.strtab' + #0;
  shstrOff := Length(shstr); shstr := shstr + '.shstrtab' + #0;

  GasOutLen := 0;
  SetLength(GasOut, 4096);
  { ELF header, patched at the end }
  GasPut($464C457F, 4);
  if GasElf32 then GasPut(1, 1) else GasPut(2, 1);   { ELFCLASS32 / 64 }
  GasPut(1, 1); GasPut(1, 1); GasPut(0, 1);
  GasPut(0, 8);
  GasPut(1, 2);            { ET_REL }
  if GasElf32 then GasPut(3, 2) else if GasA64 then GasPut(183, 2) else GasPut(62, 2);  { EM_386 / EM_AARCH64 / EM_X86_64 }
  GasPut(1, 4);
  GasPut(0, GasW);         { entry }
  GasPut(0, GasW);         { phoff }
  GasPut(0, GasW);         { shoff, patched }
  GasPut(0, 4);            { flags }
  if GasElf32 then GasPut(52, 2) else GasPut(64, 2);
  GasPut(0, 2); GasPut(0, 2);
  if GasElf32 then GasPut(40, 2) else GasPut(64, 2); { shentsize }
  if shstrIdx >= $FEFF then ErrorNoPos('this assembler file has more than 65279 sections');
  GasPut(shstrIdx + 1, 2); { shnum }
  GasPut(shstrIdx, 2);     { shstrndx }

  for k := 0 to nSec - 1 do
  begin
    if GasSecAlign[k] > 1 then GasPadTo(GasSecAlign[k]);
    secOff[k] := GasOutLen;
    if GasSecType[k] <> 8 then GasPutStr(Copy(GasSecData[k], 1, Integer(GasSecLen[k])));
  end;
  for k := 0 to nSec - 1 do
    if relCnt[k] > 0 then
    begin
      GasPadTo(8);
      relOff[k] := GasOutLen;
      for i := 0 to GasRelCount - 1 do
        if GasRelSec[i] = k then
        begin
          if GasRelSym[i] < 0 then shndx := 1 + (-GasRelSym[i] - 1)
          else shndx := GasSymOut[GasRelSym[i]];
          if GasElf32 then
          begin
            GasPut(GasRelOff[i], 4);
            GasPut((Int64(shndx) shl 8) or GasRelType[i], 4);
          end
          else
          begin
            GasPut(GasRelOff[i], 8);
            GasPut((Int64(shndx) shl 32) or GasRelType[i], 8);
            GasPut(GasRelAdd[i], 8);
          end;
        end;
    end;
  GasPadTo(8);
  symOff := GasOutLen;
  GasPut(0, GasSymEnt);
  for k := 0 to nSec - 1 do
    GasPutSym(0, 3, k + 1, 0);
  { locals first, then globals: two passes over the same order used above }
  for i := 0 to GasSymCount - 1 do
    if (GasSymOut[i] >= 0) and (GasSymOut[i] < firstGlobal) then
    begin
      if GasSymSec[i] = -2 then   { a constant: absolute, as gas writes it }
        GasPutSymSz(symtabNames[i], GasSymType[i], $FFF1, GasSymVal[i], GasSymSz[i])
      else
        GasPutSymSz(symtabNames[i], GasSymType[i], GasSymSec[i] + 1, GasSymVal[i], GasSymSz[i]);  { STB_LOCAL }
    end;
  for i := 0 to GasSymCount - 1 do
    if GasSymOut[i] >= firstGlobal then
    begin
      if GasSymWeak[i] then bind := 2 else bind := 1;
      typ := GasSymType[i];
      if GasSymSec[i] >= 0 then
        GasPutSymSz(symtabNames[i], (bind shl 4) or typ, GasSymSec[i] + 1, GasSymVal[i], GasSymSz[i])
      else if GasSymSec[i] = -2 then
        GasPutSymSz(symtabNames[i], (bind shl 4) or typ, $FFF1, GasSymVal[i], GasSymSz[i])
      else if GasSymComSize[i] > 0 then
        GasPutSymSz(symtabNames[i], (bind shl 4) or typ, $FFF2, GasSymComAlign[i], GasSymComSize[i])
      else
        GasPutSym(symtabNames[i], (bind shl 4) or typ, 0, 0);
    end;
  strDataOff := GasOutLen;
  GasPutStr(strtab);
  shstrDataOff := GasOutLen;
  GasPutStr(shstr);
  GasPadTo(8);
  shOff := GasOutLen;
  if GasElf32 then GasPutAt(32, shOff, 4) else GasPutAt(40, shOff, 8);
  { section headers }
  if GasElf32 then GasPut(0, 40) else GasPut(0, 64);
  for k := 0 to nSec - 1 do
  begin
    if GasSecType[k] = 8 then i := GasSecSize[k] else i := Integer(GasSecLen[k]);
    GasPutShdr(secNameOff[k], GasSecType[k], GasSecFlags[k], secOff[k], i, 0, 0, GasSecAlign[k], GasSecEntSize[k]);
  end;
  for k := 0 to nSec - 1 do
    if relCnt[k] > 0 then
    begin
      if GasElf32 then
        GasPutShdr(relNameOff[k], 9, $40, relOff[k], Int64(relCnt[k]) * 8, symTabIdx, k + 1, 4, 8)
      else
        GasPutShdr(relNameOff[k], 4, $40, relOff[k], Int64(relCnt[k]) * 24, symTabIdx, k + 1, 8, 24);
    end;
  { .symtab .strtab .shstrtab }
  GasPutShdr(symNameOff, 2, 0, symOff, Int64(nSyms) * GasSymEnt, strTabIdx, firstGlobal, GasW, GasSymEnt);
  GasPutShdr(strOff, 3, 0, strDataOff, Length(strtab), 0, 0, 1, 0);
  GasPutShdr(shstrOff, 3, 0, shstrDataOff, Length(shstr), 0, 0, 1, 0);
  ElfLnkOpen(path);
  ElfLnkWrite(GasOut, GasOutLen);
  ElfLnkClose(path);
end;

{ ---- the entry point ---- }

procedure GasResetPass;
var i: Integer;
begin
  GasIfN := 0;
  SetLength(GasSubOwner, 0);
  GasSubCur := 0; GasSubPending := 0; GasSubEnterLen := 0;
  GasSecCount := 0; GasSymCount := 0; GasNumCount := 0; GasFixCount := 0;
  GasMacCount := 0; GasMacCounter := 0; GasDepth := 0; GasCollect := 0;
  GasRelCount := 0; GasTmpCount := 0;
  GasBrN := 0; GasBrGrew := False; GasPvN := 0; GasAlN := 0;
  for i := 0 to GAS_SYM_HASH - 1 do GasSymHead[i] := -1;
  GasCode32 := GasElf32;
  GasCode16 := False;
  GasCode16Gcc := False;
  GasAddSec('.text', 1, 6);
  GasAddSec('.data', 1, 3);
  GasAddSec('.bss', 8, 3);
  GasCur := 0; GasPrev := 0; GasPushN := 0;
end;

procedure GasAssemble(var src: AnsiString; const inPath, outPath, baseDir: AnsiString; useCpp: Boolean);
var i, j, p, m, passes: Integer; redo: Boolean;
begin
  GasFile := inPath;
  GasOldN := 0; passes := 0;
  SetLength(GasBrLong, 0);
  if useCpp then
  begin
{$ifdef PXX_NO_CFRONT}
    ErrorNoPos('a .S file needs the C preprocessor, and this compiler was built with PXX_NO_CFRONT');
{$else}
    CPAsmSource := True;
    CPreprocess(src, baseDir);
    CPAsmSource := False;
    { The preprocessor's blue paint (#1 before an identifier its own macro
      produced, C 6.10.3.4) is for the C lexer, which skips it. In assembly
      it split the token: `#define cfi_startproc .cfi_startproc` gave `.`,
      #1, `cfi_startproc`, read as a directive named `.` (libffi's win64.S
      through ffi_cfi.h). Not text: drop it before the assembler reads.
      bug-gas-the-preprocessor-paint-byte-splits-an-asm-token
      Its no-paste separator (#2, put between two characters of adjacent
      tokens that could otherwise join) is a token break to the C lexer;
      gcc -E writes a SPACE there, and so does this. Left in, GRUB's
      `#define RAX %rax` + `jmp *RAX` read as `*` #2 `%rax`, not a register.
      bug-gas-the-no-paste-byte-is-left-in-asm-source }
    j := 0;
    for i := 1 to Length(src) do
      if src[i] <> #1 then
      begin
        Inc(j);
        if src[i] = #2 then src[j] := ' '
        else if j <> i then src[j] := src[i];
      end;
    SetLength(src, j);
    { --dump-pp: the preprocessed text, as gcc -E -x assembler-with-cpp
      gives it (a linker script, vmlinux.lds.S), and no object }
    if DumpPp then begin write(src); Halt(0); end;
{$endif}
  end;
  repeat
    GasResetPass;
{$ifndef PXX_NO_AARCH64}
    GasLitCount := 0; GasLitSeq := 0;
{$endif}
    GasLComN := 0;
    GasProcessText(src);
    if GasIfN <> 0 then GasError('.if without .endif');
    for i := 0 to GasLComN - 1 do
    begin
      GasSwitchTo('.bss', '', '', False);
      GasAlign(GasLComAl[i], 0, False, -1);
      GasDefine(GasLComSym[i]);
      GasEmitFill(GasLComCnt[i], 0);
    end;
{$ifndef PXX_NO_AARCH64}
    if GasA64 then GasA64FlushLits(-1);
{$endif}
    GasSubClose;
    GasResolve;
    { a label difference read early that the labels did not come to: again,
      with this pass's values }
    redo := False;
    for i := 0 to GasPvN - 1 do
    begin
      p := GasPvP[i]; m := GasPvM[i];
      if (GasSymSec[p] < 0) or (GasSymSec[p] <> GasSymSec[m]) then
        GasError('a label difference needed as a constant is of labels in two sections: '
                 + GasSymName[p] + ' - ' + GasSymName[m]);
      if GasSymVal[p] - GasSymVal[m] <> GasPvV[i] then redo := True;
    end;
    if redo then
    begin
      Inc(passes);
      if passes > 20 then GasError('label differences did not settle in 20 passes');
      if Length(GasOldSec) < GasSymCount then
      begin
        SetLength(GasOldSec, GasSymCount);
        SetLength(GasOldVal, GasSymCount);
      end;
      for i := 0 to GasSymCount - 1 do
      begin
        GasOldSec[i] := GasSymSec[i]; GasOldVal[i] := GasSymVal[i];
      end;
      GasOldN := GasSymCount;
    end;
  until (not GasBrGrew) and (not redo);
  GasWriteObject(outPath);
end;
