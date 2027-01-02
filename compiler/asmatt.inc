{ ---- GNU / AT&T inline-asm template reader, x86-64 ------------------------

  A GNU inline-asm template is TEXT in AT&T syntax. asmenc.inc's x86-64 engine
  is Intel syntax and reads TOKENS from the Pascal lexer, so the two share no
  surface at all: `movq 1*8(%0), %3` against `mov rdx, [rax+8]`. That gap is the
  whole of this file. It is NOT a second assembler -- every instruction it
  reads is handed to AsmDispatch, the one encoder, with the same AsmOp* globals
  AsmParseOperand fills. A construct reachable through two shapes gets
  normalised here rather than growing a second encoding path, because the
  second path is the one that stays broken.

  Note the asymmetry that makes this file necessary for x86-64 and not for the
  other five targets: i386, aarch64, arm32, xtensa and riscv32 go through
  AsmParseBodyText*, which emits TEXT LINES for a per-target engine to read at
  codegen, so a template could in principle be handed to them nearly as
  written. x86-64 encodes into AsmBytes at parse time and never sees text.

  WHAT IS DELIBERATELY NOT HERE. Labels and branches: a template that jumps
  needs a target, and pxx resolves asm labels within one asm statement, so a
  local label is buildable but nothing asks for one yet. Symbols: an operand
  naming a C global. `%N` operand substitution is refused HERE and implemented
  by the caller's binding table -- this file only reports that a placeholder
  was seen, so the operand work can land separately from the syntax work.

  feature-c-gnu-inline-asm-with-a-non-empty-template }

const
  { How a `%N` in the template resolves. The caller binds each operand to a
    fixed register BEFORE encoding -- see the pinning note in
    feature-c-gnu-inline-asm-with-a-non-empty-template -- so substitution never
    has to happen as text and never has to wait for codegen. }
  ATTBIND_NONE = 0;
  ATTBIND_REG  = 1;   { %N is a register: `"r"`, `"rm"`, `"a"` and friends }
  ATTBIND_MEM  = 2;   { %N is the FRAME SLOT at AttBindOff[n]: `"m"` }
  ATTBIND_IMM  = 3;   { %N is the constant AttBindImm[n]: `"i"`, `"n"` }
  ATTBIND_MEMREG = 4; { %N is `(reg)`, reg holding the object's address: an `"m"` dereference }
  ATT_MAX_LABELS = 64;

var
  AttSrc     : AnsiString;   { the template being read }
  AttPos     : Integer;      { 1-based cursor into AttSrc }
  AttExtended: Boolean;      { extended asm: `%%` is an escaped `%`, `%N` an operand }
  AttMaxOpnd : Integer;      { highest %N seen, or -1 -- the caller checks it }
  AttBindKind: array[0..MAX_CASM_OPERANDS-1] of Integer;
  AttBindReg : array[0..MAX_CASM_OPERANDS-1] of Integer;
  AttBindSize: array[0..MAX_CASM_OPERANDS-1] of Integer;  { bytes; 0 = let the suffix say }
  { ATTBIND_MEM only: the operand's frame offset, i.e. the disp of [rbp+disp32].
    It is a SEPARATE lane from AttBindReg on purpose -- parking an offset in a
    field named Reg is how a value gets read as the thing its name promises. }
  AttBindOff : array[0..MAX_CASM_OPERANDS-1] of Integer;
  AttBindImm : array[0..MAX_CASM_OPERANDS-1] of Int64;
  { ATTBIND_IMM only: the Syms index of a global whose ADDRESS the operand is
    (`"i"(&var)`), AttBindImm its addend; -1 for a plain constant. }
  AttBindGlob: array[0..MAX_CASM_OPERANDS-1] of Integer;
  { ATTBIND_IMM only: the Procs index of a function the operand names
    (`"i"(fn)`, alternative_call's [old]), for `call %c[old]`; else -1 }
  AttBindProc: array[0..MAX_CASM_OPERANDS-1] of Integer;
  { `call %cN` of such an operand: the AsmBytes offset of the placeholder,
    its length, and the function. AsmBlitBuffered emits the real call
    there; CAsmEncodeSectioned turns one in a replacement section into a
    PC32 (AttRegionEncode: the placeholder is E8 rel32 then). }
  AsmProcFixPos, AsmProcFixLen, AsmProcFixProc: array of Integer;
  AsmProcFixCount: Integer;
  AttRegionEncode: Boolean;
  { `[name] "c"(expr)` -- the name a template spells as %[name]. }
  AttBindName: array[0..MAX_CASM_OPERANDS-1] of AnsiString;
  AttBindCount: Integer;
  { Numeric local labels (`1:`, referenced as `1b` / `1f`), per template.
    Ordinals, not byte offsets, decide b and f: a label written just before
    an instruction shares that instruction's start offset, and gas reads
    `1b` there as the label, `1f` as the NEXT definition. }
  AttInstrOrd : Integer;
  AttLblCount : Integer;
  AttLblNum, AttLblOrd, AttLblPos : array[0..ATT_MAX_LABELS-1] of Integer;
  AttFixCount : Integer;
  AttFixPos, AttFixEnd, AttFixNum, AttFixOrd : array[0..ATT_MAX_LABELS-1] of Integer;
  AttFixFwd : array[0..ATT_MAX_LABELS-1] of Boolean;
  AttPendLblNum : Integer;     { label of the AOP_RIPLBL operand being encoded }
  AttPendRipDisp : Int64;      { the disp32 of a `disp(%rip)` operand: AttPendLblNum = -1 }
  AttPendLblFwd : Boolean;
  { The GNU as frontend (gasfront.inc) reads instructions through this same
    reader, with three liberties an inline-asm template never needs: a bare
    absolute address, a memory operand with no base, and -- under `.code32` --
    32-bit address registers. Off for every inline-asm statement. }
  AttGasMode   : Boolean;
  AttGasCode32 : Boolean;

{ Clear every binding. Called on its own for an operand-free template, so a
  stale binding from an earlier statement can never satisfy a `%N`. }
{ An error a kept body cannot have but a dropped one may (gcc never emits
  an unused static inline): inside a routine it waits in CProcDeferredErr,
  raised after DCE if the routine is live; elsewhere it is raised now. }
procedure AttDeferOrError(const msg: AnsiString);
begin
  if CurProc < 0 then Error(msg);
  if Length(CProcDeferredErr) <= CurProc then SetLength(CProcDeferredErr, CurProc + 256);
  if CProcDeferredErr[CurProc] = '' then
    CProcDeferredErr[CurProc] := msg + ' (in ' + Procs[CurProc].Name + ')';
end;

procedure AttResetBindings;
var i: Integer;
begin
  for i := 0 to MAX_CASM_OPERANDS - 1 do
  begin
    AttBindKind[i] := ATTBIND_NONE;
    AttBindReg[i] := 0;
    AttBindSize[i] := 0;
    AttBindOff[i] := 0;
    AttBindImm[i] := 0;
    AttBindGlob[i] := -1;
    AttBindProc[i] := -1;
    AttBindName[i] := '';
  end;
  AttBindCount := 0;
end;

procedure AttBindOperand(n, kind, reg, size, off: Integer);
begin
  AttBindKind[n] := kind;
  AttBindReg[n] := reg;
  AttBindSize[n] := size;
  AttBindOff[n] := off;
  if n >= AttBindCount then AttBindCount := n + 1;
end;

procedure AttBindImmOperand(n: Integer; v: Int64);
begin
  AttBindOperand(n, ATTBIND_IMM, 0, 0, 0);
  AttBindImm[n] := v;
end;

procedure AttNameOperand(n: Integer; const nm: AnsiString);
begin
  AttBindName[n] := nm;
end;

{ ---- the i386 sink: the same parse, rendered as TEXT ----------------------

  x86-64 encodes an inline-asm block into AsmBytes at PARSE time and an AN_ASM
  node's Left/Right name that byte span. Every other target captures TEXT LINES
  that its own engine assembles at CODEGEN, and there the same two fields name a
  line span. The convention is per-target and there is exactly one of it per
  target, which is the property worth keeping.

  So an i386 GNU template is read by the SAME AT&T parser -- one syntax reader,
  not two -- and only the last step changes: instead of handing the parsed
  AsmOp* slots to AsmDispatch, this renders them as the Intel line
  AsmParseBodyText386 would have captured, and asmtext_386.inc assembles it.
  Giving i386's IR_ASM a second, byte-span form was the alternative; it is less
  code and it puts two mechanisms behind one concept on one target, which is the
  smell normalise-dont-special-case.md is about.

  WHAT THIS DELIBERATELY DOES NOT DO is encode i386 bytes here. It would work --
  the forms these templates use are byte-identical in both modes, measured with
  gas -- and it would mean this file quietly assembling for a target whose
  assembler is somewhere else. The one engine per target stays the one engine.

  Mnemonics are whitelisted rather than passed through. asmtext_386.inc reports
  an unknown mnemonic at CODEGEN, which is a long way from the template that
  wrote it; the list below fails at parse time with the offending word. It is
  the same "a narrower feature with an honest refusal" rule the constraint
  classes follow. }

var
  AttSinkText: Boolean;   { render Intel lines for asmtext_386 instead of bytes }
  { i386 numeric local labels: the k-th definition of `N:` in a template is
    the text label `.LattN_k`; `Nb` names the latest one, `Nf` the next.
    asmtext_386 scopes labels to the asm block (Asm386BlockBegin), so the
    names only have to differ inside one template. }
  AttSinkLblNum, AttSinkLblDefs: array[0..31] of Integer;
  AttSinkLblCount: Integer;
  { Set by the C parser around a template of a routine gcc may never emit (a
    `static` one, or one from an imported header): an instruction the encoder
    does not know is then RECORDED in AttUnknown (the first one) instead of
    stopping the compile, and the parser poisons the routine with it. }
  AttPoisonable: Boolean;
  AttUnknown: AnsiString;

procedure AttUnsupported(const mn: AnsiString);
begin
  if AttPoisonable then
  begin
    if AttUnknown = '' then AttUnknown := mn;
    { past the rest of this instruction, so its operands are not read as
      the next one; the span is dropped anyway }
    while (AttPos <= Length(AttSrc)) and (AttSrc[AttPos] <> ';')
          and (AttSrc[AttPos] <> #10) do
      Inc(AttPos);
    Exit;
  end;
  Error('C: inline asm template has an unsupported instruction: ' + mn);
end;

function AttRegName386(num, size: Integer): AnsiString;
begin
  Result := '';
  if size = 4 then
  begin
    if num = 0 then Result := 'eax' else if num = 1 then Result := 'ecx'
    else if num = 2 then Result := 'edx' else if num = 3 then Result := 'ebx'
    else if num = 4 then Result := 'esp' else if num = 5 then Result := 'ebp'
    else if num = 6 then Result := 'esi' else if num = 7 then Result := 'edi';
  end
  else if size = 2 then
  begin
    if num = 0 then Result := 'ax' else if num = 1 then Result := 'cx'
    else if num = 2 then Result := 'dx' else if num = 3 then Result := 'bx'
    else if num = 4 then Result := 'sp' else if num = 5 then Result := 'bp'
    else if num = 6 then Result := 'si' else if num = 7 then Result := 'di';
  end
  else if size = 1 then
  begin
    { Only the four low-byte names exist without a REX prefix; 4..7 at this
      width are ah/ch/dh/bh, which name a DIFFERENT part of the register and
      are not what an operand pinned to esi could ever have meant. }
    if num = 0 then Result := 'al' else if num = 1 then Result := 'cl'
    else if num = 2 then Result := 'dl' else if num = 3 then Result := 'bl'
    else
      Error('C: inline asm on i386 has no low-byte name for register '
            + AIntToStr(num) + ' — only al, cl, dl and bl exist');
  end
  else
    Error('C: inline asm on i386 has no ' + AIntToStr(size * 8)
          + '-bit register — a 64-bit operand needs a 64-bit target');
  if Result = '' then
    Error('C: inline asm on i386 has no register number ' + AIntToStr(num));
end;

var
  { set while rendering sgdt/sidt/lgdt/lidt, whose memory operand is a
    6-byte descriptor of no register width: no size keyword is written.
    GRUB's gdb idt.c. bug-c-i386-inline-asm-for-grub-pc }
  AttSizeAny: Boolean;

function AttSizeKw386(size: Integer): AnsiString;
begin
  if AttSizeAny and (size <> 1) and (size <> 2) and (size <> 4) then begin Result := ''; Exit; end;
  if size = 1 then Result := 'byte'
  else if size = 2 then Result := 'word'
  else if size = 4 then Result := 'dword'
  else
  begin
    Error('C: inline asm on i386 cannot address ' + AIntToStr(size)
          + ' bytes of memory in one instruction');
    Result := '';
  end;
end;

{ A signed displacement, written so AsmTextOperand's split-on-first-+/- reads
  it back as the same number. }
function AttDisp386(d: Int64): AnsiString;
begin
  if d < 0 then Result := '-' + AsmEncIntToStr(-d)
  else Result := '+' + AsmEncIntToStr(d);
end;

function AttRender386(slot: Integer): AnsiString;
begin
  Result := '';
  if AsmOpKind[slot] = AOP_REG then
    Result := AttRegName386(AsmOpReg[slot], AsmOpSize[slot])
  else if AsmOpKind[slot] = AOP_IMM then
    Result := AsmEncIntToStr(AsmOpVal[slot])
  { a segment register, es..gs = 0..5: GRUB's gdb idt.c reads %cs with
    `mov %%cs, %%ax`; asmtext_386 encodes mov to/from it (8C/8E).
    bug-c-i386-inline-asm-for-grub-pc }
  else if (AsmOpKind[slot] = AOP_SREG) and (AsmOpReg[slot] >= 0) and (AsmOpReg[slot] <= 5) then
    Result := Copy('escsssdsfsgs', AsmOpReg[slot] * 2 + 1, 2)
  { a control register (cr0..cr4): asmtext_386's mov to/from it }
  else if (AsmOpKind[slot] = AOP_CREG) and (AsmOpReg[slot] >= 0) and (AsmOpReg[slot] <= 4) then
    Result := 'cr' + AsmEncIntToStr(AsmOpReg[slot])
  else if AsmOpKind[slot] = AOP_MEM then
    { A frame slot. The size keyword is always written: the i386 engine refuses
      a memory ALU or `mul` operand whose width nothing else fixes, and a
      keyword next to a register that already fixes it is harmless. }
    Result := AttSizeKw386(AsmOpSize[slot]) + ' [ebp'
              + AttDisp386(AsmOpVal[slot]) + ']'
  else if AsmOpKind[slot] = AOP_MEMR then
  begin
    if AsmOpIndex[slot] >= 0 then
      Error('C: inline asm on i386 cannot write [base+index*scale]'
            + ' — the i386 text engine has no SIB form');
    Result := AttSizeKw386(AsmOpSize[slot]) + ' ['
              + AttRegName386(AsmOpReg[slot], 4)
              + AttDisp386(AsmOpVal[slot]) + ']';
  end
  else
    Error('C: inline asm on i386 has an operand form the text sink'
          + ' cannot write');
end;

{ The mnemonics asmtext_386.inc actually assembles. Kept here rather than
  exported from there because this is a statement about what THIS path may
  emit, and a wider list would only move the failure to codegen. }
function AttKnows386(const mn: AnsiString): Boolean;
begin
  Result := CaseEqual(mn,'mov') or CaseEqual(mn,'lea')
    or CaseEqual(mn,'add') or CaseEqual(mn,'adc') or CaseEqual(mn,'sub')
    or CaseEqual(mn,'sbb') or CaseEqual(mn,'and') or CaseEqual(mn,'or')
    or CaseEqual(mn,'xor') or CaseEqual(mn,'cmp') or CaseEqual(mn,'test')
    or CaseEqual(mn,'mul') or CaseEqual(mn,'imul') or CaseEqual(mn,'div')
    or CaseEqual(mn,'idiv') or CaseEqual(mn,'neg') or CaseEqual(mn,'not')
    or CaseEqual(mn,'inc') or CaseEqual(mn,'dec') or CaseEqual(mn,'bswap')
    or CaseEqual(mn,'int')
    or CaseEqual(mn,'shl') or CaseEqual(mn,'sal') or CaseEqual(mn,'shr')
    or CaseEqual(mn,'sar') or CaseEqual(mn,'rol') or CaseEqual(mn,'ror')
    or CaseEqual(mn,'push') or CaseEqual(mn,'pop')
    or CaseEqual(mn,'pushw') or CaseEqual(mn,'popw')
    or CaseEqual(mn,'movzx') or CaseEqual(mn,'movsx')
    or CaseEqual(mn,'nop') or CaseEqual(mn,'cdq') or CaseEqual(mn,'leave')
    or CaseEqual(mn,'ret') or CaseEqual(mn,'cpuid')
    or CaseEqual(mn,'int3') or CaseEqual(mn,'ud2')
    { GRUB i386-pc. bug-c-i386-inline-asm-for-grub-pc }
    or CaseEqual(mn,'cli') or CaseEqual(mn,'sti') or CaseEqual(mn,'hlt')
    or CaseEqual(mn,'sgdt') or CaseEqual(mn,'sidt') or CaseEqual(mn,'lgdt') or CaseEqual(mn,'lidt')
    or CaseEqual(mn,'rdtsc') or CaseEqual(mn,'rdtscp') or CaseEqual(mn,'rdmsr') or CaseEqual(mn,'wrmsr')
    or CaseEqual(mn,'rdpkru') or CaseEqual(mn,'wrpkru') or CaseEqual(mn,'endbr64') or CaseEqual(mn,'endbr32')
    or CaseEqual(mn,'rdpmc') or CaseEqual(mn,'wbinvd') or CaseEqual(mn,'invd') or CaseEqual(mn,'pause')
    or CaseEqual(mn,'pushf') or CaseEqual(mn,'pushfl') or CaseEqual(mn,'pushfd')
    or CaseEqual(mn,'popf') or CaseEqual(mn,'popfl') or CaseEqual(mn,'popfd')
    or CaseEqual(mn,'in') or CaseEqual(mn,'out')
    or CaseEqual(mn,'bsr') or CaseEqual(mn,'bsf') or CaseEqual(mn,'xchg')
    or CaseEqual(mn,'cld') or CaseEqual(mn,'std')
    or CaseEqual(mn,'movsb') or CaseEqual(mn,'movsw') or CaseEqual(mn,'movsl')
    or CaseEqual(mn,'stosb') or CaseEqual(mn,'stosw') or CaseEqual(mn,'stosl')
    or CaseEqual(mn,'lodsb') or CaseEqual(mn,'lodsw') or CaseEqual(mn,'lodsl')
    or CaseEqual(mn,'cmpsb') or CaseEqual(mn,'cmpsw') or CaseEqual(mn,'cmpsl')
    or CaseEqual(mn,'scasb') or CaseEqual(mn,'scasw') or CaseEqual(mn,'scasl')
    or CaseEqual(mn,'lfence') or CaseEqual(mn,'mfence') or CaseEqual(mn,'sfence')
    { the x87 probe of Linux's setup cpuflags.c (has_fpu) }
    or CaseEqual(mn,'fninit') or CaseEqual(mn,'fnstsw') or CaseEqual(mn,'fnstcw')
    { Linux's bitops and the setcc of its CC_SET, which the 16-bit setup
      code (arch/x86/boot) includes }
    or CaseEqual(mn,'bt') or CaseEqual(mn,'bts') or CaseEqual(mn,'btr') or CaseEqual(mn,'btc')
    or (AsmStartsWith(mn, 'set') and (Length(mn) > 3) and (AsmCC(AsmTail(mn, 3)) >= 0));
end;

{ The one seam. Either the x86-64 byte encoder or the i386 text sink; the parse
  above this point is identical for both. }
function AttEmitInstr(const mn: AnsiString; nops: Integer): Boolean;
var line: AnsiString;
    k: Integer;
begin
  if not AttSinkText then
  begin
    Result := AsmDispatch(mn, nops);
    Exit;
  end;
  if not AttKnows386(mn) then begin Result := False; Exit; end;
  { an operand already poisoned the routine (a rip-relative one): its span
    is dropped, so nothing is written }
  if AttPoisonable and (AttUnknown <> '') then begin Result := True; Exit; end;
  if nops > 2 then
    Error('C: inline asm on i386 cannot write the three-operand form of ' + mn);
  { a memory operand with no suffix to size it takes the width of the
    register beside it, as gas does: `mov 28(%edx), %esi` is a dword.
    MicroPython's py/nlrx86.c nlr_jump. feature-c-naked-functions-and-file-scope-code-asm-on-i386 }
  if nops = 2 then
    for k := 0 to 1 do
      if ((AsmOpKind[k] = AOP_MEM) or (AsmOpKind[k] = AOP_MEMR)) and (AsmOpSize[k] = 0) and
         (AsmOpKind[1 - k] = AOP_REG) and (AsmOpSize[1 - k] > 0) then
        AsmOpSize[k] := AsmOpSize[1 - k];
  line := mn;
  AttSizeAny := CaseEqual(mn, 'sgdt') or CaseEqual(mn, 'sidt') or
                CaseEqual(mn, 'lgdt') or CaseEqual(mn, 'lidt');
  if nops >= 1 then line := line + ' ' + AttRender386(0);
  AttSizeAny := False;
  if nops >= 2 then line := line + ',' + AttRender386(1);
  { a shift or rotate with one operand shifts by one, as gas reads it
    (`shrw %cx`, Linux's setup video.c) }
  if (nops = 1) and (CaseEqual(mn, 'shl') or CaseEqual(mn, 'sal') or CaseEqual(mn, 'shr') or
     CaseEqual(mn, 'sar') or CaseEqual(mn, 'rol') or CaseEqual(mn, 'ror')) then
    line := line + ',1';
  AsmAddInlineLine(line, 0, 0);
  Result := True;
end;

{ The span an AN_ASM node carries is whatever its TARGET's convention says --
  AsmBytes on x86-64, InlineAsmLine everywhere else. Reading the wrong counter
  here would not error; it would name a real span of the wrong thing. }
procedure AttBeginBlock(var startOff: Integer);
begin
  if AttSinkText then startOff := InlineAsmLineCount
  else startOff := AsmBytesCount;
end;

procedure AttEndBlock(startOff: Integer; var len: Integer);
begin
  if AttSinkText then len := InlineAsmLineCount - startOff
  else len := AsmBytesCount - startOff;
end;

{ ---- character-level scanning ---- }

function AttAtEnd: Boolean;
begin
  Result := AttPos > Length(AttSrc);
end;

function AttPeek: Char;
begin
  if AttAtEnd then Result := Chr(0) else Result := AttSrc[AttPos];
end;

function AttPeek2: Char;
begin
  if AttPos + 1 > Length(AttSrc) then Result := Chr(0)
  else Result := AttSrc[AttPos + 1];
end;

function AttIsHSpace(c: Char): Boolean;
begin
  Result := (c = ' ') or (c = Chr(9)) or (c = Chr(13));
end;

function AttIsDigit(c: Char): Boolean;
begin
  Result := (c >= '0') and (c <= '9');
end;

function AttIsAlpha(c: Char): Boolean;
begin
  Result := ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z'))
            or (c = '_') or (c = '.');
end;

{ Horizontal whitespace and comments, never a newline: a newline separates
  instructions and the line loop has to see it. GNU as treats `#` as a comment
  to end of line on x86; `/* */` and `//` are accepted too because a template
  is C text and people write C comments in it. }
procedure AttSkipSpace;
begin
  while not AttAtEnd do
  begin
    if AttIsHSpace(AttPeek) then Inc(AttPos)
    else if AttPeek = '#' then
      while (not AttAtEnd) and (AttPeek <> Chr(10)) do Inc(AttPos)
    else if (AttPeek = '/') and (AttPeek2 = '/') then
      while (not AttAtEnd) and (AttPeek <> Chr(10)) do Inc(AttPos)
    else if (AttPeek = '/') and (AttPeek2 = '*') then
    begin
      Inc(AttPos, 2);
      while (not AttAtEnd) and not ((AttPeek = '*') and (AttPeek2 = '/')) do Inc(AttPos);
      if AttAtEnd then Error('C: inline asm template has an unterminated /* comment');
      Inc(AttPos, 2);
    end
    else Exit;
  end;
end;

{ True at an instruction separator: end of template, a newline, or `;`, which
  GNU as accepts as a statement separator on x86. }
function AttAtSeparator: Boolean;
begin
  Result := AttAtEnd or (AttPeek = Chr(10)) or (AttPeek = ';');
end;

procedure AttSkipSeparators;
begin
  while (not AttAtEnd) and (AttAtSeparator or AttIsHSpace(AttPeek)) do
  begin
    if AttIsHSpace(AttPeek) then AttSkipSpace else Inc(AttPos);
  end;
end;

function AttReadWord: AnsiString;
begin
  Result := '';
  while (not AttAtEnd) and (AttIsAlpha(AttPeek) or AttIsDigit(AttPeek)) do
  begin
    Result := Result + AttPeek;
    Inc(AttPos);
  end;
end;

{ ---- the constant expressions a displacement may be written as -------------

  `1*8(%0)` and `2*4(%0)` are how tls_sp_c32.c writes every limb offset, so
  folding `*` is not optional. GNU as folds the full C precedence set here;
  this handles + - * / and parenthesised subexpressions, which is everything a
  displacement is ever written with, and refuses the rest by name rather than
  guessing a precedence. }

function AttParseAddExpr: Int64; forward;

function AttParseNumber: Int64;
var v: Int64; d: Integer; sawDigit: Boolean;
begin
  v := 0;
  sawDigit := False;
  if (AttPeek = '0') and ((AttPeek2 = 'x') or (AttPeek2 = 'X')) then
  begin
    Inc(AttPos, 2);
    while not AttAtEnd do
    begin
      d := -1;
      if AttIsDigit(AttPeek) then d := Ord(AttPeek) - Ord('0')
      else if (AttPeek >= 'a') and (AttPeek <= 'f') then d := Ord(AttPeek) - Ord('a') + 10
      else if (AttPeek >= 'A') and (AttPeek <= 'F') then d := Ord(AttPeek) - Ord('A') + 10;
      if d < 0 then Break;
      v := v * 16 + d;
      sawDigit := True;
      Inc(AttPos);
    end;
    if not sawDigit then Error('C: inline asm template has a 0x with no digits after it');
    Result := v;
    Exit;
  end;
  while (not AttAtEnd) and AttIsDigit(AttPeek) do
  begin
    v := v * 10 + (Ord(AttPeek) - Ord('0'));
    sawDigit := True;
    Inc(AttPos);
  end;
  if not sawDigit then Error('C: inline asm template expected a number');
  Result := v;
end;

function AttReadOperandNumber: Integer; forward;
function AttReadNamedOperand: Integer; forward;

function AttParsePrimary: Int64;
var pcN: Integer;
begin
  AttSkipSpace;
  if AttPeek = '(' then
  begin
    Inc(AttPos);
    Result := AttParseAddExpr;
    AttSkipSpace;
    if AttPeek <> ')' then Error('C: inline asm template expected ) in a displacement');
    Inc(AttPos);
    Exit;
  end;
  { The empty parens are load-bearing, not style: a BARE own name in this
    dialect reads Result rather than recursing, so `-AttParsePrimary` would
    negate an uninitialised Result and silently fold every `-8(%rbp)` to
    garbage. The compiler warns about it, and the warning is the whole reason
    this is written out. }
  if AttPeek = '-' then begin Inc(AttPos); Result := -AttParsePrimary(); Exit; end;
  if AttPeek = '+' then begin Inc(AttPos); Result := AttParsePrimary(); Exit; end;
  { `~`, bitwise not, as gas: `andq $~0x4000, (%rsp)` clears EFLAGS.NT in
    Rainyday's panictest. feature-c-inline-asm-int3-not-and-rainyday-units }
  if AttPeek = '~' then begin Inc(AttPos); Result := not AttParsePrimary(); Exit; end;
  { `$%c1`, `$%c[n]+4`: a constant ("i") operand printed bare, inside an
    immediate or a displacement expression. Linux writes `movl $%c1, %0`
    and `$%P[n]`; the operand reader handles %c only as a whole operand. }
  if AttExtended and (AttPeek = '%') and
     ((AttPeek2 = 'c') or (AttPeek2 = 'P') or (AttPeek2 = 'p')) and
     (AttPos + 2 <= Length(AttSrc)) and
     (AttIsDigit(AttSrc[AttPos + 2]) or (AttSrc[AttPos + 2] = '[')) then
  begin
    Inc(AttPos, 2);
    if AttPeek = '[' then pcN := AttReadNamedOperand else pcN := AttReadOperandNumber;
    if (AttBindKind[pcN] <> ATTBIND_IMM) or (AttBindGlob[pcN] >= 0) then
      Error('C: inline asm template uses %c on operand %' + AIntToStr(pcN)
            + ' inside an expression, which needs a plain constant ("i"/"n") operand');
    Result := AttBindImm[pcN];
    Exit;
  end;
  Result := AttParseNumber;
end;

function AttParseMulExpr: Int64;
var v, rhs: Int64; op: Char;
begin
  v := AttParsePrimary;
  AttSkipSpace;
  while (AttPeek = '*') or (AttPeek = '/') do
  begin
    op := AttPeek;
    Inc(AttPos);
    rhs := AttParsePrimary;
    if op = '*' then v := v * rhs
    else
    begin
      if rhs = 0 then Error('C: inline asm template divides by zero in a displacement');
      v := v div rhs;
    end;
    AttSkipSpace;
  end;
  Result := v;
end;

function AttParseAddExpr: Int64;
var v: Int64; op: Char;
begin
  v := AttParseMulExpr;
  AttSkipSpace;
  while (AttPeek = '+') or (AttPeek = '-') do
  begin
    op := AttPeek;
    Inc(AttPos);
    if op = '+' then v := v + AttParseMulExpr else v := v - AttParseMulExpr;
    AttSkipSpace;
  end;
  Result := v;
end;

{ movs/cmps/stos/lods/scas + b/w/l/q, no operands: emit and report True.
  The i386 sink refuses them by name rather than rendering an unchecked line. }
function AttStringOp(const mn: AnsiString): Boolean;
var b: AnsiString; sz: Char; op: Integer;
begin
  Result := False;
  { the port string ops insb/insw/insl (6C/6D) and outsb/outsw/outsl
    (6E/6F): byte, word with 66, dword; there is no quad form. Linux's
    lib/iomap.c ioread8_rep is `rep insb`. }
  if (Length(mn) = 4) and CaseEqual(Copy(mn, 1, 3), 'ins') or
     (Length(mn) = 5) and CaseEqual(Copy(mn, 1, 4), 'outs') then
  begin
    sz := AsmRegLower(mn[Length(mn)]);
    if not ((sz = 'b') or (sz = 'w') or (sz = 'l')) then Exit;
    AttSkipSpace;
    if not AttAtSeparator then Exit;
    if AttSinkText then
      Error('C: inline asm string instruction ' + mn + ' is not supported on the i386 path');
    if Length(mn) = 4 then op := $6C else op := $6E;
    if sz = 'w' then AsmB($66);
    if sz = 'b' then AsmB(op) else AsmB(op + 1);
    Result := True;
    Exit;
  end;
  if Length(mn) <> 5 then Exit;
  b := Copy(mn, 1, 4); sz := mn[5];
  if CaseEqual(b, 'movs') then op := $A4
  else if CaseEqual(b, 'cmps') then op := $A6
  else if CaseEqual(b, 'stos') then op := $AA
  else if CaseEqual(b, 'lods') then op := $AC
  else if CaseEqual(b, 'scas') then op := $AE
  else Exit;
  { movsd/cmpsd WITHOUT operands are the dword string ops (gas: "assuming
    movsl was meant"); with operands they are SSE's scalar double move and
    compare, which the operand check below leaves to the SSE path.
    feature-gas-what-libffi-x86-assembly-needs }
  if (sz = 'd') and (CaseEqual(b, 'movs') or CaseEqual(b, 'cmps')) then sz := 'l';
  if not ((sz = 'b') or (sz = 'w') or (sz = 'l') or (sz = 'q')) then Exit;
  AttSkipSpace;
  if not AttAtSeparator then Exit;     { an explicit-operand form: not handled here }
  { i386: the line itself, which asmtext_386 encodes (Asm386StringOp, b w l;
    Linux's setup video.c pads with a bare `stosw`) }
  if AttSinkText then
  begin
    if sz = 'q' then
      Error('C: inline asm string instruction ' + mn + ' needs a 64-bit target');
    AsmAddInlineLine(LowerCase(b) + sz, 0, 0);
    Result := True;
    Exit;
  end;
  if sz = 'w' then AsmB($66);
  if sz = 'q' then
  begin
    if TARGET_PTR_SIZE <> 8 then Error('C: inline asm ' + mn + ' needs a 64-bit target');
    AsmB($48);
  end;
  if sz = 'b' then AsmB(op) else AsmB(op + 1);
  Result := True;
end;

{ ---- operands -------------------------------------------------------------

  `%` is the interesting character and it means three different things:

    %rax   a register           (basic asm, or after a `%%` escape)
    %%rax  a register           (extended asm -- `%%` IS the escape)
    %0     operand 0            (extended asm only)

  gcc's rule is that `%` is only special when the statement HAS operand
  sections. A basic `asm("movq %rax, %rbx")` -- no colons anywhere -- passes
  its template through untouched, which is why `%%` there would be an error
  rather than an escape. AttExtended carries that distinction rather than
  guessing from what the text looks like. }

{ Read a register reference, cursor sitting on its leading `%`. ONE place
  decides how many `%` a register wears, so the memory-operand path and the
  top-level operand path cannot drift apart on it: extended asm requires the
  `%%` escape, basic asm forbids it. Being lenient about that would mean
  reading `%b0` -- an operand with a size modifier -- as a register named b0. }
{ es cs ss ds fs gs, numbered as ModRM.reg names them in 8C/8E; -1 if none. }
function AttSegRegNum(const nm: AnsiString): Integer;
begin
  Result := -1;
  if (Length(nm) <> 2) or (AsmRegLower(nm[2]) <> 's') then Exit;
  case AsmRegLower(nm[1]) of
    'e': Result := 0;
    'c': Result := 1;
    's': Result := 2;
    'd': Result := 3;
    'f': Result := 4;
    'g': Result := 5;
  end;
end;

{ cr0 cr2 cr3 cr4 cr8 -- the control registers that exist in long mode. }
function AttCtlRegNum(const nm: AnsiString): Integer;
begin
  Result := -1;
  if (Length(nm) <> 3) or (AsmRegLower(nm[1]) <> 'c') or (AsmRegLower(nm[2]) <> 'r') then Exit;
  case nm[3] of
    '0': Result := 0;
    '2': Result := 2;
    '3': Result := 3;
    '4': Result := 4;
    '8': Result := 8;
  end;
end;

procedure AttParseRegisterRef(slot: Integer);
var nm: AnsiString; num, size: Integer;
begin
  if AttPeek <> '%' then Error('C: inline asm template expected a register');
  Inc(AttPos);
  if AttExtended then
  begin
    if AttPeek <> '%' then
      Error('C: inline asm template needs %% before a register name in an'
            + ' extended asm statement (one % introduces an operand)');
    Inc(AttPos);
  end;
  { gas takes blanks after the %: Linux's nospec-branch.h writes
    `x86_pred_cmd (% rip)` through __stringify }
  while (AttPos <= Length(AttSrc)) and (AttSrc[AttPos] in [' ', #9]) do Inc(AttPos);
  nm := AttReadWord;
  if nm = '' then Error('C: inline asm template expected a register name after %');
  num := AttSegRegNum(nm);
  if num >= 0 then
  begin
    AsmOpKind[slot] := AOP_SREG; AsmOpReg[slot] := num; AsmOpSize[slot] := 2;
    Exit;
  end;
  num := AttCtlRegNum(nm);
  { db0..db7 / dr0..dr7, the debug registers (NetBSD's x86 dbregs, rump
    repro g14c): carried as a control register numbered 16 + n, which the
    mov-to/from-cr encoder turns into 0F 21 / 0F 23. }
  if (num < 0) and (Length(nm) = 3) and (AsmRegLower(nm[1]) = 'd') and
     ((AsmRegLower(nm[2]) = 'r') or (AsmRegLower(nm[2]) = 'b')) and (nm[3] >= '0') and (nm[3] <= '7') then
    num := 16 + Ord(nm[3]) - Ord('0');
  if num >= 0 then
  begin
    AsmOpKind[slot] := AOP_CREG; AsmOpReg[slot] := num; AsmOpSize[slot] := 8;
    Exit;
  end;
  { %ah %ch %dh %bh by NAME: the same numbering and flag as the %h<n> operand
    modifier above (base register + 4, size 1, no REX), so every REX-only
    combination is refused by the same EncHigh8Check. NetBSD's byte_swap_2.S
    `xchgb %ah,%al`, strcmp.S `movb %cl,%ch`. }
  if (Length(nm) = 2) and (AsmRegLower(nm[2]) = 'h') then
  begin
    num := -1;
    case AsmRegLower(nm[1]) of
      'a': num := 0;
      'c': num := 1;
      'd': num := 2;
      'b': num := 3;
    end;
    if num >= 0 then
    begin
      AsmOpKind[slot] := AOP_REG;
      AsmOpReg[slot] := num + 4;
      AsmOpSize[slot] := 1;
      AsmHigh8Operand := True;
      Exit;
    end;
  end;
  if not AsmRegNum(nm, num, size) then
    Error('C: inline asm template has an unknown register: ' + nm);
  AsmOpKind[slot] := AOP_REG;
  AsmOpReg[slot] := num;
  AsmOpSize[slot] := size;
end;

{ Inside ( ), a register may be written directly or named by an operand:
  `1*8(%0)` is how tls_sp_c32.c reaches every limb, and %0 there is an `"r"`
  operand holding a pointer. Both spellings land in the same slot as a plain
  register, so the memory parser below does not need to know which it got.
  (AttReadOperandNumber and AttReadNamedOperand are declared forward above
  AttParsePrimary, which reads %c<n> inside an expression.) }
procedure AttParseBaseOrOperand(slot: Integer);
var n: Integer; c3: Char;
begin
  { %q<n> / %q[name] (and %k): an operand as a base with its WIDTH named --
    `(%q[prob])`, xz-utils' range decoder, where prob is a pointer and %q
    is what it already is on x86-64. The width the modifier names is the
    address size checked below, exactly as for a written register. }
  if AttExtended and (AttPeek = '%') and ((AttPeek2 = 'q') or (AttPeek2 = 'k')) then
  begin
    if AttPos + 2 <= Length(AttSrc) then c3 := AttSrc[AttPos + 2] else c3 := Chr(0);
    if AttIsDigit(c3) or (c3 = '[') then
    begin
      Inc(AttPos);
      if AttPeek = 'q' then AsmOpSize[slot] := 8 else AsmOpSize[slot] := 4;
      Inc(AttPos);
      if AttPeek = '[' then n := AttReadNamedOperand else n := AttReadOperandNumber;
      if AttBindKind[n] <> ATTBIND_REG then
        Error('C: inline asm template uses the memory operand %' + AIntToStr(n)
              + ' as an address register');
      AsmOpKind[slot] := AOP_REG;
      AsmOpReg[slot] := AttBindReg[n];
      Exit;
    end;
  end;
  if AttExtended and (AttPeek = '%') and (AttIsDigit(AttPeek2) or (AttPeek2 = '[')) then
  begin
    Inc(AttPos);
    { %[name] names an operand as a base too: `leal 1(%[x]),%[y]` (rump
      repro g14c) }
    if AttPeek = '[' then n := AttReadNamedOperand
    else n := AttReadOperandNumber;
    if AttBindKind[n] <> ATTBIND_REG then
      Error('C: inline asm template uses the memory operand %' + AIntToStr(n)
            + ' as an address register');
    AsmOpKind[slot] := AOP_REG;
    AsmOpReg[slot] := AttBindReg[n];
    AsmOpSize[slot] := AttBindSize[n];
    Exit;
  end;
  AttParseRegisterRef(slot);
end;

{ A memory operand: [disp] ( base [, index [, scale]] ). AT&T also writes a
  bare `disp` for an absolute address and `sym(%rip)` for a symbol; neither is
  read here, and both refuse by name below rather than encoding something
  plausible. }
procedure AttParseMemory(slot: Integer; disp: Int64; sawDisp: Boolean);
var num, size, idxNum, idxSize, addrSize: Integer; scale: Int64; addr32: Boolean;
    rp: Integer;
begin
  { AttPos is on '(' }
  Inc(AttPos);
  AttSkipSpace;
  { `disp(%rip)` with a number: [rip+disp32], disp counted from the end of
    the instruction as gas reads it. Linux's _THIS_IP_ is
    `lea 0(%%rip), %0`. The label form's AOP_RIPLBL, with no label
    (AttPendLblNum = -1) and the displacement written straight in. }
  rp := AttPos;
  if (rp <= Length(AttSrc)) and (AttSrc[rp] = '%') then
  begin
    Inc(rp);
    if AttExtended and (rp <= Length(AttSrc)) and (AttSrc[rp] = '%') then Inc(rp);
    if (rp + 2 <= Length(AttSrc)) and CaseEqual(Copy(AttSrc, rp, 3), 'rip') and
       ((rp + 3 > Length(AttSrc)) or not (AttSrc[rp + 3] in ['a'..'z', 'A'..'Z', '0'..'9', '_'])) then
    begin
      if (TargetArch <> TARGET_X86_64) or (AttGasMode and AttGasCode32) then
      begin
        { in a static or header routine it poisons the routine, as an unknown
          instruction does: Linux's asm/asm.h rip_rel_ptr, a static inline
          `leaq %c1(%%rip)` that the 16-bit setup code (arch/x86/boot, i386)
          includes and never calls }
        if AttPoisonable then
        begin
          AttUnsupported('a rip-relative operand');
          Exit;
        end;
        Error('C: inline asm template addresses memory rip-relative, which 32-bit code has no rip for');
      end;
      if (disp < -2147483648) or (disp > 2147483647) then
        Error('C: inline asm template: a rip-relative displacement must fit 32 bits');
      AttPos := rp + 3;
      AttSkipSpace;
      if AttPeek <> ')' then Error('C: inline asm template expected ) after %rip');
      Inc(AttPos);
      AttPendLblNum := -1;
      AttPendLblFwd := False;
      AttPendRipDisp := disp;
      AsmOpKind[slot] := AOP_RIPLBL;
      AsmOpVal[slot] := 0;
      AsmOpSize[slot] := 0;
      Exit;
    end;
  end;
  { An address register is as wide as an address: 8 on x86-64, 4 on i386 --
    and 4 under the GNU as frontend's `.code32`, where the register's NUMBER
    encodes exactly as the 64-bit one with no 0x67 prefix. }
  addrSize := TARGET_PTR_SIZE;
  if AttGasMode then
    if AttGasCode32 then addrSize := 4 else addrSize := 8;
  if AttGasMode and (AttPeek = ',') then
  begin
    num := -1;               { `disp(,%idx,s)`: no base }
    size := addrSize;
  end
  else
  begin
    AttParseBaseOrOperand(slot);
    num := AsmOpReg[slot];
    size := AsmOpSize[slot];
  end;
  { An address register is as wide as an address. That is 8 on x86-64 and 4 on
    i386, and it is not a matter of taste: `(%eax)` in 64-bit mode is a
    different, address-size-prefixed encoding, and `(%rax)` does not exist in
    32-bit mode at all. }
  { A 32-bit base in 64-bit mode is 32-bit ADDRESSING: the 0x67 prefix, which
    is exactly what gcc+gas emit when an `int` operand is the base --
    `leal 1(%[x]),%[y]` with x an int assembles to 67 8d 47 01. Emitted here,
    during operand parsing, because nothing of this instruction has been
    emitted yet (only a lock prefix, which may precede it). The index, if
    any, must then be 32-bit too, as gas requires. }
  addr32 := (not AttSinkText) and (addrSize = 8) and (size = 4);
  if addr32 then
    AsmB($67)
  else if size <> addrSize then
    Error('C: inline asm template needs a ' + AIntToStr(addrSize * 8)
          + '-bit base register inside ( )');
  idxNum := -1; scale := 1;
  AttSkipSpace;
  { `(%rsi, 1)`: gas reads a NUMBER after the base as a scale with no index
    register, i.e. plain (%rsi) (GRUB's relocator_common.S). }
  if (AttPeek = ',') and (AttPos + 1 <= Length(AttSrc)) then
  begin
    idxSize := AttPos + 1;
    while (idxSize <= Length(AttSrc)) and (AttSrc[idxSize] in [' ', #9]) do Inc(idxSize);
    if (idxSize <= Length(AttSrc)) and (AttSrc[idxSize] in ['1', '2', '4', '8']) then
    begin
      AttPos := idxSize;
      scale := AttParseAddExpr;
      if scale <> 1 then
        Error('C: inline asm template has a scale with no index register');
      AttSkipSpace;
    end;
  end;
  if AttPeek = ',' then
  begin
    Inc(AttPos);
    AttSkipSpace;
    AttParseBaseOrOperand(slot);
    idxNum := AsmOpReg[slot];
    idxSize := AsmOpSize[slot];
    if AttGasMode and (not addr32) and (idxSize <> addrSize) then
      Error('asm: needs a ' + AIntToStr(addrSize * 8) + '-bit index register inside ( )');
    if addr32 and (idxSize <> 4) then
      Error('C: inline asm template mixes a 32-bit base with a '
            + AIntToStr(idxSize * 8) + '-bit index inside ( )');
    if (not AttGasMode) and (not addr32) and (idxSize <> 8) then
      Error('C: inline asm template needs a 64-bit index register inside ( )');
    AttSkipSpace;
    if AttPeek = ',' then
    begin
      Inc(AttPos);
      AttSkipSpace;
      scale := AttParseAddExpr;
      if (scale <> 1) and (scale <> 2) and (scale <> 4) and (scale <> 8) then
        Error('C: inline asm template memory scale must be 1, 2, 4 or 8');
      AttSkipSpace;
    end;
  end;
  if AttPeek <> ')' then Error('C: inline asm template expected ) to close a memory operand');
  Inc(AttPos);
  AsmOpKind[slot] := AOP_MEMR;
  AsmOpReg[slot] := num;
  AsmOpIndex[slot] := idxNum;
  AsmOpScale[slot] := Integer(scale);
  if sawDisp then AsmOpVal[slot] := disp else AsmOpVal[slot] := 0;
  AsmOpSize[slot] := 0;   { the mnemonic's suffix supplies it }
end;

{ Read the digits of a `%N` and check that the caller actually bound operand
  N. An unbound one is the difference between substituting a register and
  substituting whatever happened to be in the table, so it refuses rather than
  defaulting. }
function AttReadOperandNumber: Integer;
var n: Integer;
begin
  n := 0;
  while (not AttAtEnd) and AttIsDigit(AttPeek) do
  begin
    n := n * 10 + (Ord(AttPeek) - Ord('0'));
    Inc(AttPos);
    if n >= MAX_CASM_OPERANDS then Break;
  end;
  if n > AttMaxOpnd then AttMaxOpnd := n;
  if AttBindCount = 0 then
    Error('C: inline asm template uses %' + AIntToStr(n)
          + ' but the statement declares no operands');
  if (n >= AttBindCount) or (AttBindKind[n] = ATTBIND_NONE) then
    Error('C: inline asm template uses %' + AIntToStr(n)
          + ', which is not one of its ' + AIntToStr(AttBindCount) + ' operands');
  Result := n;
end;

{ `%[name]` -> the operand's number. The cursor is on the '['. }
function AttReadNamedOperand: Integer;
var nm: AnsiString; i: Integer;
begin
  Inc(AttPos);
  nm := '';
  while (not AttAtEnd) and (AttPeek <> ']') do
  begin
    nm := nm + AttPeek;
    Inc(AttPos);
  end;
  if AttAtEnd then Error('C: inline asm template has an unclosed %[' + nm);
  Inc(AttPos);
  Result := -1;
  for i := 0 to AttBindCount - 1 do
    if (AttBindName[i] <> '') and (AttBindName[i] = nm) then Result := i;
  if Result < 0 then
    Error('C: inline asm template uses %[' + nm + '], which names no operand');
  if Result > AttMaxOpnd then AttMaxOpnd := Result;
end;

{ Is the text at the cursor a numeric label reference, `<digits>f` or
  `<digits>b`, followed by '('? Only the shape is checked; nothing moves. }
function AttAtLabelRef: Boolean;
var p: Integer;
begin
  Result := False;
  p := AttPos;
  if (p > Length(AttSrc)) or not AttIsDigit(AttSrc[p]) then Exit;
  while (p <= Length(AttSrc)) and AttIsDigit(AttSrc[p]) do Inc(p);
  if (p > Length(AttSrc)) or not ((AttSrc[p] = 'f') or (AttSrc[p] = 'b')) then Exit;
  Inc(p);
  while (p <= Length(AttSrc)) and AttIsHSpace(AttSrc[p]) do Inc(p);
  Result := (p <= Length(AttSrc)) and (AttSrc[p] = '(');
end;

var
  { .code32 inside an x86-64 template (Rainyday syscall32test: lretq into
    compat mode, 32-bit code, lret back). The encoder is the 64-bit one; in
    32-bit code its bytes mean the same as long as no REX and no rip-relative
    operand appears, so those are refused, a global stays absolute, and the
    few forms that differ (push/pop, lret, push $label) are written here.
    feature-c-inline-asm-code32-mode }
  AttCode32: Boolean;
  AttInstrStart: Integer;
  { By AsmGlobFix index: the start and end of the instruction that fixup is
    in, set when that instruction is finished (AttNoteRipFix). The bytes
    after the displacement make the rip-relative addend (AsmBlitBuffered). }
  AttGlobFixInsnAt, AttGlobFixInsnEnd: array[0..MAX_ASM_GLOBFIX-1] of Integer;
  AttRipNoted: Integer;   { AttNoteRipFix calls so far (AttEncodeTemplate asks whether a statement made one) }

{ `1f(%rip)` / `1b(%rip)`: the address of a numeric local label in this same
  template. Only rip may be the base: a label is a code address, and rip-
  relative is how 64-bit code names one without a relocation. }
procedure AttParseLabelRef(slot: Integer);
var n: Integer; nm: AnsiString;
begin
  if AttCode32 then
    Error('C: inline asm template addresses a label rip-relative in .code32,'
          + ' where 32-bit code has no rip');
  if AttSinkText then
    Error('C: inline asm template references a local label, which the i386'
          + ' path does not support');
  n := 0;
  while AttIsDigit(AttPeek) do
  begin
    n := n * 10 + (Ord(AttPeek) - Ord('0'));
    Inc(AttPos);
  end;
  AttPendLblFwd := AttPeek = 'f';
  AttPendLblNum := n;
  Inc(AttPos);
  AttSkipSpace;
  Inc(AttPos);                                   { '(' }
  AttSkipSpace;
  if AttPeek <> '%' then Error('C: inline asm template expected %rip after a label');
  Inc(AttPos);
  if AttExtended then
  begin
    if AttPeek <> '%' then
      Error('C: inline asm template needs %% before rip in an extended asm statement');
    Inc(AttPos);
  end;
  nm := AttReadWord;
  if not CaseEqual(nm, 'rip') then
    Error('C: inline asm template can only address a local label as label(%rip)');
  AttSkipSpace;
  if AttPeek <> ')' then Error('C: inline asm template expected ) after %rip');
  Inc(AttPos);
  AsmOpKind[slot] := AOP_RIPLBL;
  AsmOpVal[slot] := 0;
  AsmOpSize[slot] := 0;
end;

{ Bind template slot `slot` to operand n, whatever kind it was bound as. }
procedure AttUseOperand(slot, n: Integer);
begin
  if AttBindKind[n] = ATTBIND_REG then
  begin
    AsmOpKind[slot] := AOP_REG;
    AsmOpReg[slot] := AttBindReg[n];
    AsmOpSize[slot] := AttBindSize[n];
  end
  else if AttBindKind[n] = ATTBIND_IMM then
  begin
    if AttBindGlob[n] >= 0 then
      Error('C: inline asm template uses operand %' + AIntToStr(n)
            + ', the address of a variable, as an immediate; only %c'
            + AIntToStr(n) + '(%rip) is supported');
    { gcc prints an "i" operand as `$value` in AT&T, so %0 IS the immediate }
    AsmOpKind[slot] := AOP_IMM;
    AsmOpVal[slot] := AttBindImm[n];
  end
  else if AttBindKind[n] = ATTBIND_MEMREG then
  begin
    AsmOpKind[slot] := AOP_MEMR;
    AsmOpReg[slot] := AttBindReg[n];
    AsmOpIndex[slot] := -1;
    AsmOpScale[slot] := 1;
    { 0, or a follower's distance from the operand whose register it shares }
    AsmOpVal[slot] := AttBindOff[n];
    AsmOpSize[slot] := AttBindSize[n];
  end
  else
  begin
    AsmOpKind[slot] := AOP_MEM;
    AsmOpReg[slot] := 0;
    AsmOpIndex[slot] := -1;
    AsmOpScale[slot] := 1;
    AsmOpVal[slot] := AttBindOff[n];
    AsmOpSize[slot] := AttBindSize[n];
  end;
end;

var
  { The segment-override prefix byte of the instruction being read (0 =
    none): `%cs:(sym - start)`, `%fs:0`. Set by AttParseOperand, emitted
    ahead of the instruction like lock/rep. bug-asm-a-segment-override-operand }
  AttSegPfx: Integer;

procedure AttParseOperand(slot: Integer);
var disp: Int64; n, gIdx: Integer; modCh: Char; nm: AnsiString;
begin
  AsmOpKind[slot] := AOP_NONE;
  AsmOpReg[slot] := 0; AsmOpSize[slot] := 0; AsmOpVal[slot] := 0;
  AsmOpIndex[slot] := -1; AsmOpScale[slot] := 1;
  AttSkipSpace;

  { immediate }
  if AttPeek = '$' then
  begin
    Inc(AttPos);
    AsmOpKind[slot] := AOP_IMM;
    AsmOpVal[slot] := AttParseAddExpr;
    { `$1f`: a local label's address as an immediate (sync_core.h's
      iret_to_self, `pushq $1f`), which needs an absolute relocation into
      this body that the reader does not make. Read as 0 and refused only
      if the body is kept (CProcDeferredErr) }
    if ((AttPeek = 'f') or (AttPeek = 'b')) and (AttPos >= 2) and (AttSrc[AttPos - 1] in ['0'..'9']) then
    begin
      Inc(AttPos);
      AsmOpVal[slot] := 0;
      AttDeferOrError('C: inline asm uses a local label''s address as an immediate ($Nf), which is not supported');
    end;
    Exit;
  end;

  if AttPeek = '%' then
  begin
    if AttExtended and (AttPeek2 <> '%') then
    begin
      Inc(AttPos);
      { %N, or a SIZE MODIFIER on it: %b0 is operand 0's low byte, %w0 its
        16-bit half. gcc calls these operand modifiers and they select a
        REGISTER WIDTH, not a different operand.

        THIS COMMENT USED TO LIST %b0 / %w0 / %k0 / %l0 AND THE CODE READ NONE
        OF THEM -- only a bare digit. The comment was the aspiration and the
        code was the truth, which is the pairing CLAUDE.md says to decide
        rather than reconcile. Decided by measuring: across every header on
        this box the modifiers that actually occur are %w1 (12), %b0 (6),
        %w0 (5) and %h0 (4), and no %k, %l, %q or %z at all. So b and w are
        built and the rest stay refused by name.

        %h IS DELIBERATELY NOT HERE and it is not an oversight -- it is the
        high byte (%ah/%ch/%dh/%bh), which this backend cannot NAME. At size 1
        EncPrefixAndREX FORCES a REX prefix for register numbers 4..7, because
        in the encoder's vocabulary those are spl/bpl/sil/dil; a REX prefix is
        also precisely what makes %ah unencodable. So emitting %h0 as
        (reg 4, size 1) would assemble silently to spl -- a wrong REGISTER with
        no diagnostic, which is the class this project treats as most
        expensive. It needs a high-byte operand kind in the shared x86-64
        encoder, which is Track A and is filed separately.
        bug-c-inline-asm-constraint-q-is-unsupported-and-it-blocks-every-sdl-header }
      { %k and %q (the 32- and 64-bit names) joined b and w for rump's
        x86 headers (`movl %k0,%k0`, rump repro g14c) -- the same arm,
        another width. }
      if (AttPeek = 'b') or (AttPeek = 'w') or (AttPeek = 'k') or (AttPeek = 'q') then
      begin
        modCh := AttPeek;
        Inc(AttPos);
        { the operand by number (%b0) or by NAME (%b[code]) -- gcc takes
          both; xz-utils' range decoder writes `mov (%[in_ptr]), %b[code]` }
        if AttPeek = '[' then n := AttReadNamedOperand
        else
        begin
          if not AttIsDigit(AttPeek) then
            Error('C: inline asm template has a size modifier %' + modCh
                  + ' that is not followed by an operand number or [name]');
          n := AttReadOperandNumber;
        end;
        if AttBindKind[n] <> ATTBIND_REG then
          Error('C: inline asm template applies the size modifier %' + modCh
                + ' to operand %' + AIntToStr(n) + ', which is a memory operand'
                + ' — a width modifier selects a register half');
        AsmOpKind[slot] := AOP_REG;
        AsmOpReg[slot] := AttBindReg[n];
        case modCh of
          'b': AsmOpSize[slot] := 1;
          'w': AsmOpSize[slot] := 2;
          'k': AsmOpSize[slot] := 4;
        else
          AsmOpSize[slot] := 8;
        end;
        Exit;
      end;
      { %h<n>: the HIGH byte of operand n -- %ah/%ch/%dh/%bh. The encoder
        numbers these 4..7 at size 1 with NO REX prefix, which is the same
        numbering the disassembler already prints
        ('al','cl','dl','bl','ah','ch','dh','bh', asmdisasm_x64.inc), so the
        high form of base register r is simply r + 4.

        ONLY a/b/c/d HAVE a high byte, and the refusal below is the whole
        safety of this arm: an operand allocated to rsi or r10 has no %h form
        at all, and r+4 would silently name a DIFFERENT register that does
        exist. The Q constraint class exists precisely to guarantee the base is
        one of the four, so a template pairing %h with a plain "r" is the shape
        that reaches this error -- and it is a real mistake in the source, not
        a gap here. AsmPrefixAndREX carries the matching ISA refusal for the
        REX-only combinations.
        bug-a-the-x86-64-encoder-cannot-name-a-high-byte-register }
      if AttPeek = 'h' then
      begin
        Inc(AttPos);
        if AttPeek = '[' then n := AttReadNamedOperand
        else
        begin
          if not AttIsDigit(AttPeek) then
            Error('C: inline asm template has a size modifier %h that is not'
                  + ' followed by an operand number or [name]');
          n := AttReadOperandNumber;
        end;
        if AttBindKind[n] <> ATTBIND_REG then
          Error('C: inline asm template applies %h to operand %'
                + AIntToStr(n) + ', which is a memory operand — a high-byte'
                + ' modifier selects a register half');
        if (AttBindReg[n] < 0) or (AttBindReg[n] > 3) then
          Error('C: inline asm template uses %h on operand %' + AIntToStr(n)
                + ', which was pinned to a register that has no high byte —'
                + ' only a, b, c and d do. Constrain that operand with "Q"'
                + ' so it can only be one of those four');
        AsmOpKind[slot] := AOP_REG;
        AsmOpReg[slot] := AttBindReg[n] + 4;
        AsmOpSize[slot] := 1;
        AsmHigh8Operand := True;
        Exit;
      end;
      if AttPeek = '[' then
      begin
        AttUseOperand(slot, AttReadNamedOperand);
        Exit;
      end;
      if AttIsDigit(AttPeek) then
      begin
        n := AttReadOperandNumber;
        if (AttBindKind[n] = ATTBIND_IMM) or (AttBindKind[n] = ATTBIND_MEMREG) then
          AttUseOperand(slot, n)
        else if AttBindKind[n] = ATTBIND_REG then
        begin
          AsmOpKind[slot] := AOP_REG;
          AsmOpReg[slot] := AttBindReg[n];
          AsmOpSize[slot] := AttBindSize[n];
        end
        else
        begin
          { An `"m"` operand is a FRAME SLOT -- `[rbp+disp32]`, the same operand
            form a named Pascal local takes -- and costs no register at all.
            That is what gcc does (it spills the value and writes `-8(%rbp)`),
            and the register it saves is not a nicety: the i386 caller-saved
            pool is five registers, and the two busybox comba blocks want one
            more than they have if every `"m"` burns one.

            It USED to be `[reg]` with the caller pinning a register to hold the
            ADDRESS. Both encode the same access; only the pressure differs. }
          AsmOpKind[slot] := AOP_MEM;
          AsmOpReg[slot] := 0;
          AsmOpIndex[slot] := -1;
          AsmOpScale[slot] := 1;
          AsmOpVal[slot] := AttBindOff[n];
          AsmOpSize[slot] := AttBindSize[n];
        end;
        Exit;
      end;
      { %c<n> / %c[name]: an "i" operand printed as the BARE constant, without
        AT&T's `$` -- which is how a constant becomes a DISPLACEMENT:
        `lea %c[off](%q[p]), %[t]` (xz-utils' range decoder). Only that
        shape is read; a bare constant standing alone would be an absolute
        address and is refused as the plain-number spelling is below. }
      { %a<n>: an operand printed as an ADDRESS. For "i"(&var) gcc writes
        `var(%rip)` (Linux's !SMP per-CPU reads: `movq %a[var], %[val]`). }
      if (AttPeek = 'a') and (AttIsDigit(AttPeek2) or (AttPeek2 = '[')) then
      begin
        Inc(AttPos);
        if AttPeek = '[' then n := AttReadNamedOperand else n := AttReadOperandNumber;
        if (AttBindKind[n] = ATTBIND_IMM) and (AttBindGlob[n] < 0) and (CurProc >= 0) and
           (CurProc < Length(CProcDeferredErr)) and (CProcDeferredErr[CurProc] <> '') then
        begin
          { a body already refused if kept (its "i" operand is a parameter:
            the unspecialised _static_cpu_has): any memory operand will do }
          AsmOpKind[slot] := AOP_MEMR;
          AsmOpVal[slot] := 0;
          AsmOpReg[slot] := 0;
          AsmOpIndex[slot] := -1;
          AsmOpScale[slot] := 1;
          AsmOpSize[slot] := 0;
          Exit;
        end;
        if (AttBindKind[n] <> ATTBIND_IMM) or (AttBindGlob[n] < 0) then
          Error('C: inline asm template applies %a to operand %' + AIntToStr(n)
                + ', which is not the address of a variable ("i"(&var))');
        AsmOpKind[slot] := AOP_GLOBAL;
        AsmOpVal[slot] := Int64(Syms[AttBindGlob[n]].Offset) + AttBindImm[n];
        AsmOpGBase[slot] := Syms[AttBindGlob[n]].Offset; AsmOpGBaseOf[slot] := AsmOpVal[slot];
        AsmOpReg[slot] := -1;
        AsmOpIndex[slot] := -1;
        AsmOpScale[slot] := 1;
        AsmOpSize[slot] := 0;
        Exit;
      end;
      { %P<n> / %p<n> print a constant bare, as %c does }
      if ((AttPeek = 'c') or (AttPeek = 'P') or (AttPeek = 'p')) and (AttIsDigit(AttPeek2) or (AttPeek2 = '[')) then
      begin
        Inc(AttPos);
        if AttPeek = '[' then n := AttReadNamedOperand else n := AttReadOperandNumber;
        if AttBindKind[n] <> ATTBIND_IMM then
          Error('C: inline asm template applies %c to operand %' + AIntToStr(n)
                + ', which is not a constant ("i"/"n") operand');
        disp := AttBindImm[n];
        AttSkipSpace;
        if AttBindGlob[n] >= 0 then
        begin
          { `"i"(&var)` as `%c1(%rip)`: the variable, addressed rip-relative,
            as `var(%rip)` is (AOP_GLOBAL) }
          if AttPeek = '(' then
          begin
            Inc(AttPos);
            AttSkipSpace;
            if AttPeek = '%' then Inc(AttPos);
            if AttPeek = '%' then Inc(AttPos);
            if not CaseEqual(AttReadWord, 'rip') then
              Error('C: inline asm template: the address of a variable (%c'
                    + AIntToStr(n) + ') may only be used as %c' + AIntToStr(n) + '(%rip)');
            AttSkipSpace;
            if AttPeek <> ')' then Error('C: inline asm template expected ) after %rip');
            Inc(AttPos);
          end
          else
            Error('C: inline asm template: the address of a variable (%c'
                  + AIntToStr(n) + ') may only be used as %c' + AIntToStr(n) + '(%rip)');
          AsmOpKind[slot] := AOP_GLOBAL;
          AsmOpVal[slot] := Int64(Syms[AttBindGlob[n]].Offset) + disp;
          AsmOpGBase[slot] := Syms[AttBindGlob[n]].Offset; AsmOpGBaseOf[slot] := AsmOpVal[slot];
          AsmOpReg[slot] := -1;
          AsmOpIndex[slot] := -1;
          AsmOpScale[slot] := 1;
          AsmOpSize[slot] := 0;
          Exit;
        end;
        if AttPeek <> '(' then
          Error('C: inline asm template uses %c outside a displacement;'
                + ' a bare constant operand is an absolute address, which is not supported');
        AttParseMemory(slot, disp, True);
        Exit;
      end;
      Error('C: inline asm template has an unsupported % escape'
            + ' — write %% for a register in an extended asm statement');
    end;
    AttParseRegisterRef(slot);
    if (AsmOpKind[slot] = AOP_SREG) and (AttPeek = ':') then
    begin
      if AttSegPfx <> 0 then Error('C: inline asm template has two segment overrides in one instruction');
      case AsmOpReg[slot] of
        0: AttSegPfx := $26;  1: AttSegPfx := $2E;  2: AttSegPfx := $36;
        3: AttSegPfx := $3E;  4: AttSegPfx := $64;
      else AttSegPfx := $65;
      end;
      Inc(AttPos);
      AttSkipSpace;
      AttParseOperand(slot);
      if (AsmOpKind[slot] <> AOP_MEMR) and (AsmOpKind[slot] <> AOP_MEM) and
         (AsmOpKind[slot] <> AOP_GLOBAL) then
        Error('C: inline asm template has a segment override on an operand that is not memory');
    end;
    Exit;
  end;

  if AttAtLabelRef then
  begin
    AttParseLabelRef(slot);
    Exit;
  end;

  { a displacement, then a required ( ) — a bare absolute address is refused }
  if AttIsDigit(AttPeek) or (AttPeek = '-') or (AttPeek = '+') or (AttPeek = '(') then
  begin
    disp := 0;
    if AttPeek <> '(' then disp := AttParseAddExpr;
    AttSkipSpace;
    if (AttPeek <> '(') and (AttGasMode or (AttSegPfx <> 0)) then
    begin
      AsmOpKind[slot] := AOP_MEMR;
      AsmOpReg[slot] := -1;
      AsmOpIndex[slot] := -1;
      AsmOpScale[slot] := 1;
      AsmOpVal[slot] := disp;
      AsmOpSize[slot] := 0;
      Exit;
    end;
    if AttPeek <> '(' then
      Error('C: inline asm template has an absolute memory address,'
            + ' which is not supported');
    AttParseMemory(slot, disp, True);
    Exit;
  end;

  { A named GLOBAL variable: `sym(%rip)`, `sym+8(%rip)`, or bare `sym`, as
    gas reads it in 64-bit code. It becomes the Intel parser's AOP_GLOBAL, a
    placeholder that the IR_ASM replay patches with EmitGlobRef -- which picks
    rip-relative or absolute itself, so both spellings land the same address.
    A local, a function or a thread-local is refused by name, as before.
    Rainyday's syscall32test saves rsp to `saved_rsp(%rip)`.
    feature-c-inline-asm-int3-not-and-rainyday-units }
  if AttIsAlpha(AttPeek) then
  begin
    nm := AttReadWord;
    gIdx := FindSym(nm);
    if (gIdx < 0) or (Syms[gIdx].Kind <> skGlobal) or AttSinkText or AttGasMode or
       ((gIdx < Length(SymTlsOffset)) and (SymTlsOffset[gIdx] >= 0)) then
      Error('C: inline asm template names the symbol "' + nm
            + '", which is not supported — operands must be registers,'
            + ' immediates, memory or a global variable');
    disp := 0;
    AttSkipSpace;
    if (AttPeek = '+') or (AttPeek = '-') then disp := AttParseAddExpr;
    AttSkipSpace;
    if AttPeek = '(' then
    begin
      Inc(AttPos);
      AttSkipSpace;
      if (AttPeek <> '%') then
        Error('C: inline asm template: a global may only be addressed as ' + nm + '(%rip)');
      Inc(AttPos);
      if AttPeek = '%' then Inc(AttPos);   { an extended template's %% }
      if not CaseEqual(AttReadWord, 'rip') then
        Error('C: inline asm template: a global may only be addressed as ' + nm + '(%rip)');
      AttSkipSpace;
      if AttPeek <> ')' then Error('C: inline asm template expected ) after %rip');
      Inc(AttPos);
    end;
    AsmOpKind[slot] := AOP_GLOBAL;
    AsmOpVal[slot] := Int64(Syms[gIdx].Offset) + disp;
    AsmOpGBase[slot] := Syms[gIdx].Offset; AsmOpGBaseOf[slot] := AsmOpVal[slot];
    AsmOpReg[slot] := -1;
    AsmOpIndex[slot] := -1;
    AsmOpScale[slot] := 1;
    AsmOpSize[slot] := 0;
    Exit;
  end;
  Error('C: inline asm template has an operand it cannot read');
end;

{ ---- mnemonics ------------------------------------------------------------

  An AT&T mnemonic carries its operand size as a b/w/l/q suffix. Stripping one
  blindly is wrong in both directions: `mul` would become `mu`, and `movq` is
  ALSO a real Intel mnemonic in AsmDispatch -- the SSE 64-bit move -- so
  handing `movq` straight through would encode an xmm instruction for a
  template that meant a 64-bit `mov`. Hence an explicit base list rather than
  a suffix rule.

  The list is deliberately short: what the four x86-64-reachable asm blocks in
  busybox's tls_sp_c32.c use, plus the rows of the same ALU table that come
  for free and are tested alongside. Everything else refuses BY NAME. A
  narrower reader with an honest refusal beats a wider one that guesses. }

function AttBaseIsKnown(const b: AnsiString): Boolean;
var k, k2: Integer;
begin
  Result := CaseEqual(b,'mov') or CaseEqual(b,'add') or CaseEqual(b,'adc')
         or CaseEqual(b,'sub') or CaseEqual(b,'sbb') or CaseEqual(b,'and')
         or CaseEqual(b,'or')  or CaseEqual(b,'xor') or CaseEqual(b,'cmp')
         or CaseEqual(b,'mul') or CaseEqual(b,'imul') or CaseEqual(b,'neg')
         or CaseEqual(b,'div') or CaseEqual(b,'idiv')
         or CaseEqual(b,'not') or CaseEqual(b,'inc') or CaseEqual(b,'dec')
         or CaseEqual(b,'test') or CaseEqual(b,'xchg') or CaseEqual(b,'lea')
         { bswapl/bswapq (SDL_endian.h's SDL_Swap32/SDL_Swap64) and `int $3`
           (SDL_assert.h's SDL_TriggerBreakpoint). `pause` is NOT here: it
           takes no operands, so it never reaches the suffix split -- the
           zero-operand arm passes it to AttEmitInstr unchanged. }
         or CaseEqual(b,'bswap') or CaseEqual(b,'int')
         { shifts and rotates (libtomcrypt's ROL/ROR/ROLc/ROL64c, dropbear).
           AsmDispatch has encoded all six since the Intel path got them; only
           this list kept the AT&T spelling out. }
         or CaseEqual(b,'shl') or CaseEqual(b,'sal') or CaseEqual(b,'shr')
         or CaseEqual(b,'sar') or CaseEqual(b,'rol') or CaseEqual(b,'ror')
         { kernel code (Gibux): port I/O, the stack ops a far return is
           built from, and the descriptor-table and TLB instructions.
           AsmSystemOp encodes them; the i386 sink refuses them by name. }
         or CaseEqual(b,'in') or CaseEqual(b,'out')
         or CaseEqual(b,'push') or CaseEqual(b,'pop')
         or CaseEqual(b,'lgdt') or CaseEqual(b,'lidt') or CaseEqual(b,'ltr')
         or CaseEqual(b,'invlpg') or CaseEqual(b,'invpcid')
         or CaseEqual(b,'clflush') or CaseEqual(b,'clflushopt')
         or CaseEqual(b,'clwb') or CaseEqual(b,'ljmp') or CaseEqual(b,'lcall')
         or CaseEqual(b,'prefetchnta') or CaseEqual(b,'prefetcht0')
         or CaseEqual(b,'prefetcht1') or CaseEqual(b,'prefetcht2')
         or CaseEqual(b,'prefetchw') or CaseEqual(b,'prefetch')
         { Gibux SMP: the atomic read-modify-writes (with `lock`, below) and
           the descriptor-register reads. rdtscp takes no operands, so it
           never reaches this list (the zero-operand arm passes it on). }
         or CaseEqual(b,'cmpxchg') or CaseEqual(b,'xadd')
         { the double-width compare-exchange, memory only (Linux's
           this_cpu_cmpxchg128); whole names, so the trailing b is no suffix }
         or CaseEqual(b,'cmpxchg8b') or CaseEqual(b,'cmpxchg16b')
         or CaseEqual(b,'bsf') or CaseEqual(b,'bsr')
         or CaseEqual(b,'popcnt') or CaseEqual(b,'tzcnt') or CaseEqual(b,'lzcnt')
         or CaseEqual(b,'bt') or CaseEqual(b,'bts') or CaseEqual(b,'btr') or CaseEqual(b,'btc')
         or CaseEqual(b,'shld') or CaseEqual(b,'shrd')
         or CaseEqual(b,'movabs')
         or CaseEqual(b,'str') or CaseEqual(b,'sldt')
         or CaseEqual(b,'sgdt') or CaseEqual(b,'sidt') or CaseEqual(b,'rdpid')
         or CaseEqual(b,'fxsave64') or CaseEqual(b,'fxrstor64')
         or CaseEqual(b,'fxsave') or CaseEqual(b,'fxrstor')
         or CaseEqual(b,'ldmxcsr') or CaseEqual(b,'stmxcsr')
         { x87 control/state (NetBSD cpufunc.h, rump g26) and lldt }
         or CaseEqual(b,'fnstcw') or CaseEqual(b,'fstcw') or CaseEqual(b,'fldcw')
         or CaseEqual(b,'fnstsw') or CaseEqual(b,'fstsw')
         or CaseEqual(b,'fnstenv') or CaseEqual(b,'fstenv') or CaseEqual(b,'fldenv')
         or CaseEqual(b,'fnsave') or CaseEqual(b,'fsave') or CaseEqual(b,'frstor')
         or CaseEqual(b,'lldt')
         or CaseEqual(b,'xsave64') or CaseEqual(b,'xrstor64')
         or CaseEqual(b,'xsaveopt64') or CaseEqual(b,'xsavec64')
         or CaseEqual(b,'xsave') or CaseEqual(b,'xrstor')
         or CaseEqual(b,'xsaveopt') or CaseEqual(b,'xsavec')
         { Linux 6.18: supervisor xsave, the fs/gs base instructions, verw
           (the MDS buffer clear), lsl/lar (the vDSO's CPU number).
           feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
         or CaseEqual(b,'xsaves') or CaseEqual(b,'xsaves64')
         or CaseEqual(b,'xrstors') or CaseEqual(b,'xrstors64')
         or CaseEqual(b,'rdfsbase') or CaseEqual(b,'rdgsbase')
         or CaseEqual(b,'wrfsbase') or CaseEqual(b,'wrgsbase')
         or CaseEqual(b,'verw') or CaseEqual(b,'verr')
         or CaseEqual(b,'lsl') or CaseEqual(b,'lar')
         or CaseEqual(b,'movnti')
         or CaseEqual(b,'rdrand') or CaseEqual(b,'rdseed')
         { set<cc> r/m8 (`rdrand %0; setc %1`); the shared encoder has it. }
         or (AsmStartsWith(b, 'set') and (Length(b) > 3) and (AsmCC(AsmTail(b, 3)) >= 0))
         { cmov<cc> r, r/m (sntrup761.c's constant-time compares: `cmovnew`).
           The shared encoder has these too. `cmovl` is cmov-if-less, not
           cmov with an l suffix, which is gas's reading as well: the whole word
           is tried as a base before a suffix is split off. }
         or (AsmStartsWith(b, 'cmov') and (Length(b) > 4) and (AsmCC(AsmTail(b, 4)) >= 0))
         { SSE2 integer moves, logic, shifts and shuffles (mbedTLS's aesni.c,
           whose AES-NI and PCLMULQDQ instructions come as `.byte`). None
           takes a size suffix: the whole word is the base. movq with an xmm
           is the SSE move, sorted out after the operands are read.
           feature-c-inline-asm-sse-and-aes-ni }
         or CaseEqual(b,'movdqu') or CaseEqual(b,'movdqa')
         or CaseEqual(b,'movntdqa') or CaseEqual(b,'movaps') or CaseEqual(b,'movups')
         { movd: xmm <-> r/m32 (libffi's x86/unix64.S); asmenc has it.
           feature-gas-what-libffi-x86-assembly-needs }
         or CaseEqual(b,'movd')
         { fldt/fstpt: the 80-bit x87 load and store, whole words (gas reads
           the t as part of the name, there is no fld+t); movss and movsd with
           OPERANDS are SSE's scalar moves -- the operandless movsd is the
           string move, which the encoder sorts out by operand count.
           feature-gas-what-libffi-x86-assembly-needs }
         or CaseEqual(b,'fldt') or CaseEqual(b,'fstpt')
         or CaseEqual(b,'movss') or CaseEqual(b,'movsd')
         { the scalar and packed float arithmetic the shared encoder has
           (AsmSseOpcode): gcc writes addsd, xorpd, ucomisd for every float
           and double. feature-gas-x87-for-gcc-4-7-4 }
         or AsmSseOpcode(b, k, k2)
         or CaseEqual(b,'cvtsi2sd') or CaseEqual(b,'cvtsi2ss')
         or CaseEqual(b,'cvttsd2si') or CaseEqual(b,'cvttss2si')
         or CaseEqual(b,'cvtsd2si') or CaseEqual(b,'cvtss2si')
         or CaseEqual(b,'movmskpd') or CaseEqual(b,'movmskps') or CaseEqual(b,'shufpd')
         or AsmSseCmpForm(b, k, k2)
         or CaseEqual(b,'pxor') or CaseEqual(b,'por')
         or CaseEqual(b,'pand') or CaseEqual(b,'pandn')
         or CaseEqual(b,'psllw') or CaseEqual(b,'psrlw') or CaseEqual(b,'psraw')
         or CaseEqual(b,'pslld') or CaseEqual(b,'psrld') or CaseEqual(b,'psrad')
         or CaseEqual(b,'psllq') or CaseEqual(b,'psrlq')
         or CaseEqual(b,'pslldq') or CaseEqual(b,'psrldq')
         or CaseEqual(b,'pshufd') or CaseEqual(b,'pshuflw') or CaseEqual(b,'pshufhw')
         { the packed-integer set and its extract/insert/mask moves (pixman's
           intrinsics). feature-c-x86-simd-intrinsics-for-pixman }
         or AsmSseIntOp(b, k, k2) or CaseEqual(b,'pmovmskb')
         or CaseEqual(b,'pextrw') or CaseEqual(b,'pinsrw')
         or CaseEqual(b,'pextrb') or CaseEqual(b,'pextrd') or CaseEqual(b,'pextrq')
         or CaseEqual(b,'pinsrb') or CaseEqual(b,'pinsrd') or CaseEqual(b,'pinsrq')
         { libgcrypt's SHA-NI path (GRUB). feature-c-inline-asm-ssse3-and-sha-ni }
         or CaseEqual(b,'paddd') or CaseEqual(b,'paddq')
         or CaseEqual(b,'psubd') or CaseEqual(b,'psubq')
         or CaseEqual(b,'pshufb') or (AsmSseImmOp(b) >= 0) or CaseEqual(b,'shufps')
         or CaseEqual(b,'crc32b') or CaseEqual(b,'crc32w') or CaseEqual(b,'crc32l') or CaseEqual(b,'crc32q')
         or CaseEqual(b,'sha256msg1') or CaseEqual(b,'sha256msg2')
         or CaseEqual(b,'sha256rnds2') or CaseEqual(b,'crc32')
         or CaseEqual(b,'sha1nexte') or CaseEqual(b,'sha1msg1') or CaseEqual(b,'sha1msg2')
         or CaseEqual(b,'sha1rnds4')
         { the AVX moves (Rainyday's avxtest; asmenc.inc has the encoding).
           feature-c-inline-asm-int3-not-and-rainyday-units }
         or CaseEqual(b,'vmovdqu') or CaseEqual(b,'vmovdqa')
         or CaseEqual(b,'vmovups') or CaseEqual(b,'vmovaps')
         or CaseEqual(b,'vmovupd') or CaseEqual(b,'vmovapd')
         { the AVX/AVX2 integer set and AVX-512's vprord/vpermi2d (Linux's
           sha256-avx*, blake2s-core). feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
         or AsmAvxIntKnown(b);
end;

{ Split an AT&T mnemonic into its Intel base and the size its suffix names.
  size 0 means "unsuffixed" -- legal AT&T when a register operand fixes the
  size, and left for AsmOpSizeOf to work out exactly as the Intel path does. }
{ AT&T's zero/sign extensions carry BOTH widths in the mnemonic: movzbl is
  movzx r32, r/m8, movslq is movsxd r64, r/m32. Six letters exactly, so the
  string moves movsb/movsw/movsl/movsq (five) never match. }
function AttSuffixWidth(c: Char): Integer;
begin
  case AsmRegLower(c) of
    'b': Result := 1;
    'w': Result := 2;
    'l': Result := 4;
    'q': Result := 8;
  else
    Result := 0;
  end;
end;

function AttMovxSpelling(const mn: AnsiString; var srcSz, dstSz: Integer;
                         var signed: Boolean): Boolean;
begin
  Result := False;
  if Length(mn) <> 6 then Exit;
  if not (CaseEqual(Copy(mn, 1, 4), 'movz') or CaseEqual(Copy(mn, 1, 4), 'movs')) then Exit;
  signed := AsmRegLower(mn[4]) = 's';
  srcSz := AttSuffixWidth(mn[5]);
  dstSz := AttSuffixWidth(mn[6]);
  if (srcSz = 0) or (dstSz = 0) or (srcSz >= dstSz) or (srcSz = 8) then Exit;
  if (srcSz = 4) and not signed then Exit;   { movzlq does not exist: use movl }
  Result := True;
end;

function AttSplitMnemonic(const mn: AnsiString; var base: AnsiString;
                          var size: Integer): Boolean;
var n: Integer; last: Char; stem: AnsiString;
begin
  Result := False;
  size := 0;
  n := Length(mn);
  if n = 0 then Exit;
  if AttBaseIsKnown(mn) then begin base := mn; Result := True; Exit; end;
  last := AsmRegLower(mn[n]);
  stem := Copy(mn, 1, n - 1);
  if not AttBaseIsKnown(stem) then Exit;
  if last = 'b' then size := 1
  else if last = 'w' then size := 2
  else if last = 'l' then size := 4
  else if last = 'q' then size := 8
  else Exit;
  base := stem;
  { gas reads the q of the FPU state saves and restores as their 64 form
    (REX.W): Linux's `fxrstorq %[fx]` (fpu/legacy.h) is fxrstor64, which
    restores the 64-bit FPU instruction and operand pointers. The suffix was
    dropped, and plain fxrstor came out. }
  if (size = 8) and (CaseEqual(stem, 'fxsave') or CaseEqual(stem, 'fxrstor') or
     CaseEqual(stem, 'xsave') or CaseEqual(stem, 'xrstor') or CaseEqual(stem, 'xsaveopt') or
     CaseEqual(stem, 'xsavec') or CaseEqual(stem, 'xsaves') or CaseEqual(stem, 'xrstors')) then
  begin
    base := stem + '64';
    size := 0;
  end;
  Result := True;
end;

{ ---- one instruction ------------------------------------------------------ }

{ The value of an all-digit label name, or -1. }
function AttReadLabelNum(const s: AnsiString): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 1 to Length(s) do
  begin
    if not AttIsDigit(s[i]) then begin Result := -1; Exit; end;
    Result := Result * 10 + (Ord(s[i]) - Ord('0'));
  end;
end;

{ After an instruction: if it reserved a rip-relative label displacement,
  remember where, and where the instruction ENDS (rip at run time). }
procedure AttNoteRipFix;
var k: Integer;
begin
  Inc(AttRipNoted);
  k := AsmGlobFixCount - 1;
  while (k >= 0) and (AsmGlobFix[k].AsmOff >= AttInstrStart) and (AsmGlobFix[k].AsmOff < AsmBytesCount) do
  begin
    AttGlobFixInsnAt[k] := AttInstrStart;
    AttGlobFixInsnEnd[k] := AsmBytesCount;
    Dec(k);
  end;
  if AttCode32 then
  begin
    k := AttInstrStart;
    while (k < AsmBytesCount) and (AsmBytes[k] in [$66, $F0, $F2, $F3, $26, $2E, $36, $3E, $64, $65]) do
      Inc(k);
    if (k < AsmBytesCount) and ((AsmBytes[k] and $F0) = $40) then
      Error('C: inline asm template: an instruction in .code32 needs a REX prefix'
            + ' (a 64-bit operand or r8-r15), which 32-bit code cannot encode');
    for k := 0 to AsmGlobFixCount - 1 do
      if AsmGlobFix[k].AsmOff >= AttInstrStart then AsmGlobFix[k].Abs32 := True;
  end;
  if AsmRipFixPos < 0 then Exit;
  if AttPendLblNum = -1 then
  begin
    { `disp(%rip)`: no label, the displacement is the number written }
    AsmBytes[AsmRipFixPos]     := Byte(AttPendRipDisp and $FF);
    AsmBytes[AsmRipFixPos + 1] := Byte((AttPendRipDisp shr 8) and $FF);
    AsmBytes[AsmRipFixPos + 2] := Byte((AttPendRipDisp shr 16) and $FF);
    AsmBytes[AsmRipFixPos + 3] := Byte((AttPendRipDisp shr 24) and $FF);
    AsmRipFixPos := -1;
    Exit;
  end;
  if AttFixCount >= ATT_MAX_LABELS then
    Error('C: inline asm template has more than ' + AIntToStr(ATT_MAX_LABELS)
          + ' label references');
  AttFixPos[AttFixCount] := AsmRipFixPos;
  AttFixEnd[AttFixCount] := AsmBytesCount;
  AttFixNum[AttFixCount] := AttPendLblNum;
  AttFixFwd[AttFixCount] := AttPendLblFwd;
  AttFixOrd[AttFixCount] := AttInstrOrd;
  Inc(AttFixCount);
  AsmRipFixPos := -1;
end;

{ Resolve every label reference of the template just encoded. `Nb` is the
  latest definition at or before the referencing instruction, `Nf` the first
  one after it -- gas's rule. }
procedure AttResolveLabels;
var i, k, tgt, d: Integer;
begin
  for i := 0 to AttFixCount - 1 do
  begin
    tgt := -1;
    for k := 0 to AttLblCount - 1 do
      if AttLblNum[k] = AttFixNum[i] then
      begin
        if AttFixFwd[i] then
        begin
          if (AttLblOrd[k] >= AttFixOrd[i]) and (tgt < 0) then tgt := AttLblPos[k];
        end
        else if AttLblOrd[k] < AttFixOrd[i] then
          tgt := AttLblPos[k];
      end;
    if tgt < 0 then
    begin
      if AttFixFwd[i] then
        Error('C: inline asm template references ' + AIntToStr(AttFixNum[i])
              + 'f, but no label ' + AIntToStr(AttFixNum[i]) + ': follows it')
      else
        Error('C: inline asm template references ' + AIntToStr(AttFixNum[i])
              + 'b, but no label ' + AIntToStr(AttFixNum[i]) + ': precedes it');
    end;
    d := tgt - AttFixEnd[i];
    { kept for the blit, which re-measures it once the layout is final }
    if AsmLblFixCount >= MAX_ASM_GLOBFIX then Error('asm: too many label references');
    AsmLblFixPos[AsmLblFixCount] := AttFixPos[i];
    AsmLblFixEnd[AsmLblFixCount] := AttFixEnd[i];
    AsmLblFixTgt[AsmLblFixCount] := tgt;
    Inc(AsmLblFixCount);
    AsmBytes[AttFixPos[i]]     := Byte(d and $FF);
    AsmBytes[AttFixPos[i] + 1] := Byte((d shr 8) and $FF);
    AsmBytes[AttFixPos[i] + 2] := Byte((d shr 16) and $FF);
    AsmBytes[AttFixPos[i] + 3] := Byte((d shr 24) and $FF);
  end;
end;

{ The .code32 forms whose bytes differ from the 64-bit encoder's:
  push/pop of a 32-bit register (50+r / 58+r), push $imm (6A ib / 68 id),
  lret (CB), and push $Nf / $Nb -- a label's ABSOLUTE address, which inline
  asm has no relocation for. That one is written position-independently:
  `call +0` pushes the address of the next instruction and `addl $(N - it),
  (%esp)` turns it into N's, so the stack ends one dword deeper holding the
  label's address, as `pushl $N` leaves it. The add changes the flags,
  which gcc treats an x86 asm statement as clobbering anyway. }
function AttCode32Special(const mn: AnsiString): Boolean;
var lm, w: AnsiString; r, n: Integer; v: Int64;
begin
  Result := False;
  lm := LowerCase(mn);
  if (lm = 'lret') or (lm = 'lretl') then
  begin
    if not AttAtSeparator then Error('C: inline asm template: lret takes no operand here');
    AsmB($CB);
    Result := True;
    Exit;
  end;
  if not ((lm = 'push') or (lm = 'pushl') or (lm = 'pop') or (lm = 'popl')) then Exit;
  Result := True;
  if AttPeek = '%' then
  begin
    Inc(AttPos);
    if AttPeek = '%' then Inc(AttPos);
    w := LowerCase(AttReadWord);
    r := -1;
    if w = 'eax' then r := 0 else if w = 'ecx' then r := 1 else if w = 'edx' then r := 2
    else if w = 'ebx' then r := 3 else if w = 'esp' then r := 4 else if w = 'ebp' then r := 5
    else if w = 'esi' then r := 6 else if w = 'edi' then r := 7;
    AttSkipSpace;
    if (r < 0) or not AttAtSeparator then
      Error('C: inline asm template: ' + mn + ' in .code32 takes a 32-bit register, an immediate or a label');
    if lm[2] = 'u' then AsmB($50 + r) else AsmB($58 + r);
    Exit;
  end;
  if (AttPeek <> '$') or (lm[2] <> 'u') then
    Error('C: inline asm template: ' + mn + ' in .code32 takes a 32-bit register, an immediate or a label');
  Inc(AttPos);
  { $Nf / $Nb }
  n := AttPos;
  while (n <= Length(AttSrc)) and AttIsDigit(AttSrc[n]) do Inc(n);
  if (n > AttPos) and (n <= Length(AttSrc)) and ((AttSrc[n] = 'f') or (AttSrc[n] = 'b')) and
     ((n = Length(AttSrc)) or not (AttIsAlpha(AttSrc[n + 1]) or AttIsDigit(AttSrc[n + 1]))) then
  begin
    AttPendLblNum := AttReadLabelNum(Copy(AttSrc, AttPos, n - AttPos));
    AttPendLblFwd := AttSrc[n] = 'f';
    AttPos := n + 1;
    AttSkipSpace;
    if not AttAtSeparator then Error('C: inline asm template has trailing text after ' + mn);
    AsmB($E8); AsmI32(0);
    r := AsmBytesCount;                 { the address the call pushed }
    AsmB($81); AsmB($04); AsmB($24);    { addl $imm32, (%esp) }
    if AttFixCount >= ATT_MAX_LABELS then
      Error('C: inline asm template has more than ' + AIntToStr(ATT_MAX_LABELS) + ' label references');
    AttFixPos[AttFixCount] := AsmBytesCount;
    AttFixEnd[AttFixCount] := r;
    AttFixNum[AttFixCount] := AttPendLblNum;
    AttFixFwd[AttFixCount] := AttPendLblFwd;
    AttFixOrd[AttFixCount] := AttInstrOrd;
    Inc(AttFixCount);
    AsmI32(0);
    Exit;
  end;
  v := AttParseAddExpr;
  AttSkipSpace;
  if not AttAtSeparator then Error('C: inline asm template has trailing text after ' + mn);
  if (v >= -128) and (v <= 127) then begin AsmB($6A); AsmB(Integer(v and $FF)); end
  else begin AsmB($68); AsmI32(v); end;
end;

{ ---- x87 ------------------------------------------------------------------- }

{ %st or %st(N) at AttPos -- %%st too, as an extended template spells it. True
  with N in idx and AttPos past it; False with AttPos unchanged. }
function AttTryX87Reg(var idx: Integer): Boolean;
var p: Integer;
begin
  Result := False;
  p := AttPos;
  if (p > Length(AttSrc)) or (AttSrc[p] <> '%') then Exit;
  Inc(p);
  if (p <= Length(AttSrc)) and (AttSrc[p] = '%') then Inc(p);
  if (p + 1 > Length(AttSrc)) or not (AttSrc[p] in ['s', 'S']) or
     not (AttSrc[p + 1] in ['t', 'T']) then Exit;
  Inc(p, 2);
  if (p <= Length(AttSrc)) and (AttSrc[p] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) then Exit;
  idx := 0;
  if (p <= Length(AttSrc)) and (AttSrc[p] = '(') then
  begin
    Inc(p);
    if (p > Length(AttSrc)) or not (AttSrc[p] in ['0'..'7']) then
      Error('C: inline asm: %st( takes a register number 0 to 7');
    idx := Ord(AttSrc[p]) - Ord('0');
    Inc(p);
    if (p > Length(AttSrc)) or (AttSrc[p] <> ')') then
      Error('C: inline asm: %st(' + AIntToStr(idx) + ' needs its )');
    Inc(p);
  end;
  AttPos := p;
  Result := True;
end;

{ The x87 floating-point instructions gcc writes for long double (and for
  float and double under -mfpmath=387): libgcc's long double routines are
  full of them. Opcode facts, in AT&T names, checked byte for byte against
  binutils as (test/gas_x87.s):
    no operands      two fixed bytes (fchs D9 E0, fld1 D9 E8, fucompp DA E9 ..)
    memory           op /ext: flds D9/0, fldl DD/0, fldt DB/5, fildl DB/0,
                     fadds D8/n, faddl DC/n, fiadds DE/n, fiaddl DA/n, where
                     n is add 0 mul 1 com 2 comp 3 sub 4 subr 5 div 6 divr 7
    %st(i),%st       D8 C0+8n+i
    %st,%st(i)       DC C0+8n+i, and DE for the popping form -- with the AT&T
                     n, so `fsub %st,%st(i)` is DC E0+i: the famous AT&T/Intel
                     swap of sub and subr is in the NAMES, not in this formula
    one register     fld D9 C0+i, fstp DD D8+i, fxch D9 C8+i, fcomi DB F0+i ..
  True when mn was one of them and is encoded. feature-gas-x87-for-gcc-4-7-4 }
function AttX87(const mn: AnsiString): Boolean;
var m, stem: AnsiString; op, ext, n, base, def, nr, i: Integer; r: array[0..1] of Integer;
    b2: Integer; wait: Boolean;
  function ArithN(const a: AnsiString): Integer;
  begin
    if a = 'add' then Result := 0 else if a = 'mul' then Result := 1
    else if a = 'com' then Result := 2 else if a = 'comp' then Result := 3
    else if a = 'sub' then Result := 4 else if a = 'subr' then Result := 5
    else if a = 'div' then Result := 6 else if a = 'divr' then Result := 7
    else Result := -1;
  end;
begin
  Result := False;
  m := LowerCase(mn);
  if (Length(m) < 2) or (m[1] <> 'f') or AttSinkText then Exit;

  { no operands }
  b2 := -1; op := $D9; wait := False;
  if m = 'fchs' then b2 := $E0 else if m = 'fabs' then b2 := $E1
  else if m = 'ftst' then b2 := $E4 else if m = 'fxam' then b2 := $E5
  else if m = 'fld1' then b2 := $E8 else if m = 'fldl2t' then b2 := $E9
  else if m = 'fldl2e' then b2 := $EA else if m = 'fldpi' then b2 := $EB
  else if m = 'fldlg2' then b2 := $EC else if m = 'fldln2' then b2 := $ED
  else if m = 'fldz' then b2 := $EE else if m = 'f2xm1' then b2 := $F0
  else if m = 'fyl2x' then b2 := $F1 else if m = 'fptan' then b2 := $F2
  else if m = 'fpatan' then b2 := $F3 else if m = 'fxtract' then b2 := $F4
  else if m = 'fprem1' then b2 := $F5 else if m = 'fdecstp' then b2 := $F6
  else if m = 'fincstp' then b2 := $F7 else if m = 'fprem' then b2 := $F8
  else if m = 'fyl2xp1' then b2 := $F9 else if m = 'fsqrt' then b2 := $FA
  else if m = 'fsincos' then b2 := $FB else if m = 'frndint' then b2 := $FC
  else if m = 'fscale' then b2 := $FD else if m = 'fsin' then b2 := $FE
  else if m = 'fcos' then b2 := $FF else if m = 'fnop' then b2 := $D0
  else if m = 'fcompp' then begin op := $DE; b2 := $D9; end
  else if m = 'fucompp' then begin op := $DA; b2 := $E9; end
  else if m = 'fnclex' then begin op := $DB; b2 := $E2; end
  else if m = 'fclex' then begin op := $DB; b2 := $E2; wait := True; end
  else if m = 'fninit' then begin op := $DB; b2 := $E3; end
  else if m = 'finit' then begin op := $DB; b2 := $E3; wait := True; end;
  if b2 >= 0 then
  begin
    if not AttAtSeparator then
      Error('C: inline asm ' + mn + ' takes no operands');
    if wait then AsmB($9B);
    AsmB(op); AsmB(b2);
    Result := True;
    Exit;
  end;

  { memory operands }
  op := -1; ext := 0;
  if m = 'flds' then begin op := $D9; ext := 0; end
  else if m = 'fldl' then begin op := $DD; ext := 0; end
  else if m = 'fldt' then begin op := $DB; ext := 5; end
  else if m = 'fsts' then begin op := $D9; ext := 2; end
  else if m = 'fstl' then begin op := $DD; ext := 2; end
  else if m = 'fstps' then begin op := $D9; ext := 3; end
  else if m = 'fstpl' then begin op := $DD; ext := 3; end
  else if m = 'fstpt' then begin op := $DB; ext := 7; end
  else if m = 'filds' then begin op := $DF; ext := 0; end
  else if m = 'fildl' then begin op := $DB; ext := 0; end
  else if (m = 'fildll') or (m = 'fildq') then begin op := $DF; ext := 5; end
  else if m = 'fists' then begin op := $DF; ext := 2; end
  else if m = 'fistl' then begin op := $DB; ext := 2; end
  else if m = 'fistps' then begin op := $DF; ext := 3; end
  else if m = 'fistpl' then begin op := $DB; ext := 3; end
  else if (m = 'fistpll') or (m = 'fistpq') then begin op := $DF; ext := 7; end
  else if m = 'fisttps' then begin op := $DF; ext := 1; end
  else if m = 'fisttpl' then begin op := $DB; ext := 1; end
  else if (m = 'fisttpll') or (m = 'fisttpq') then begin op := $DD; ext := 1; end
  else if (Length(m) > 2) and (m[Length(m)] in ['s', 'l']) then
  begin
    stem := Copy(m, 2, Length(m) - 2);
    if (Length(stem) > 1) and (stem[1] = 'i') and (ArithN(Copy(stem, 2, Length(stem) - 1)) >= 0) then
    begin
      ext := ArithN(Copy(stem, 2, Length(stem) - 1));
      if m[Length(m)] = 's' then op := $DE else op := $DA;
    end
    else if ArithN(stem) >= 0 then
    begin
      ext := ArithN(stem);
      if m[Length(m)] = 's' then op := $D8 else op := $DC;
    end;
  end;
  if op >= 0 then
  begin
    AttParseOperand(0);
    if AsmOpKind[0] in [AOP_NONE, AOP_REG, AOP_IMM] then
      Error('C: inline asm ' + mn + ' needs a memory operand');
    AttSkipSpace;
    if not AttAtSeparator then
      Error('C: inline asm template has trailing text after ' + mn);
    AsmPrefixAndREX(0, ext, 0, 0);
    AsmB(op);
    AsmModRM(ext, 0);
    Result := True;
    Exit;
  end;

  { register operands }
  n := -1; base := -1; def := -1;
  stem := Copy(m, 2, Length(m) - 1);
  if (Length(stem) > 1) and (stem[Length(stem)] = 'p') and (ArithN(Copy(stem, 1, Length(stem) - 1)) >= 0)
     and (stem <> 'comp') then
  begin
    n := ArithN(Copy(stem, 1, Length(stem) - 1));
    if n in [2, 3] then n := -1;
  end;
  if n >= 0 then op := $DE   { the popping arithmetic forms }
  else if (ArithN(stem) >= 0) and not (ArithN(stem) in [2, 3]) then n := ArithN(stem)
  else
  begin
    if m = 'fld' then begin op := $D9; base := $C0; end
    else if m = 'fst' then begin op := $DD; base := $D0; end
    else if m = 'fstp' then begin op := $DD; base := $D8; end
    else if m = 'ffree' then begin op := $DD; base := $C0; end
    else if m = 'fxch' then begin op := $D9; base := $C8; def := 1; end
    else if m = 'fucom' then begin op := $DD; base := $E0; def := 1; end
    else if m = 'fucomp' then begin op := $DD; base := $E8; def := 1; end
    else if m = 'fcom' then begin op := $D8; base := $D0; def := 1; end
    else if m = 'fcomp' then begin op := $D8; base := $D8; def := 1; end
    else if m = 'fcomi' then begin op := $DB; base := $F0; def := 1; end
    else if (m = 'fcomip') or (m = 'fcompi') then begin op := $DF; base := $F0; def := 1; end
    else if m = 'fucomi' then begin op := $DB; base := $E8; def := 1; end
    else if (m = 'fucomip') or (m = 'fucompi') then begin op := $DF; base := $E8; def := 1; end
    else if (m = 'fcmovb') or (m = 'fcmovnae') then begin op := $DA; base := $C0; end
    else if m = 'fcmove' then begin op := $DA; base := $C8; end
    else if (m = 'fcmovbe') or (m = 'fcmovna') then begin op := $DA; base := $D0; end
    else if m = 'fcmovu' then begin op := $DA; base := $D8; end
    else if (m = 'fcmovnb') or (m = 'fcmovae') then begin op := $DB; base := $C0; end
    else if m = 'fcmovne' then begin op := $DB; base := $C8; end
    else if (m = 'fcmovnbe') or (m = 'fcmova') then begin op := $DB; base := $D0; end
    else if m = 'fcmovnu' then begin op := $DB; base := $D8; end
    else Exit;   { not an x87 instruction this knows: the caller goes on }
  end;
  nr := 0;
  AttSkipSpace;
  while not AttAtSeparator do
  begin
    if nr = 2 then Error('C: inline asm ' + mn + ' takes at most two operands');
    if not AttTryX87Reg(r[nr]) then
    begin
      if (base >= 0) and ((m = 'fld') or (m = 'fst') or (m = 'fstp')) then
        Error('C: inline asm ' + mn + ' with a memory operand needs a size suffix (s, l or t)');
      Error('C: inline asm ' + mn + ' takes x87 registers, %st or %st(N)');
    end;
    Inc(nr);
    AttSkipSpace;
    if AttPeek = ',' then begin Inc(AttPos); AttSkipSpace; end
    else if not AttAtSeparator then
      Error('C: inline asm template has trailing text after ' + mn);
  end;
  if base >= 0 then
  begin
    { one register; a second one, when written, is the implied %st }
    if nr = 0 then
    begin
      if def < 0 then Error('C: inline asm ' + mn + ' needs a register');
      i := def;
    end
    else
    begin
      if (nr = 2) and (r[1] <> 0) then
        Error('C: inline asm ' + mn + ' writes to %st only');
      i := r[0];
    end;
    AsmB(op); AsmB(base + i);
  end
  else if op = $DE then
  begin
    { faddp and friends: %st,%st(i), the bare form is %st(1) }
    if nr = 0 then i := 1
    else if nr = 1 then i := r[0]
    else
    begin
      if r[0] <> 0 then Error('C: inline asm ' + mn + ' takes %st as its source');
      i := r[1];
    end;
    AsmB($DE); AsmB($C0 + 8 * n + i);
  end
  else
  begin
    if nr = 0 then Error('C: inline asm ' + mn + ' needs a register');
    if (nr = 1) or (r[1] = 0) then begin AsmB($D8); AsmB($C0 + 8 * n + r[0]); end
    else if r[0] = 0 then begin AsmB($DC); AsmB($C0 + 8 * n + r[1]); end
    else Error('C: inline asm ' + mn + ' needs %st as one of its operands');
  end;
  Result := True;
end;


{ the number of `N:` definitions seen so far in this template (i386 sink) }
function AttSinkLblSeen(num: Integer): Integer;
var k: Integer;
begin
  Result := 0;
  for k := 0 to AttSinkLblCount - 1 do
    if AttSinkLblNum[k] = num then Result := AttSinkLblDefs[k];
end;

procedure AttSinkLblDefine(num: Integer);
var k: Integer;
begin
  for k := 0 to AttSinkLblCount - 1 do
    if AttSinkLblNum[k] = num then
    begin
      Inc(AttSinkLblDefs[k]);
      Exit;
    end;
  if AttSinkLblCount > High(AttSinkLblNum) then
    Error('C: inline asm template defines more than 32 distinct local labels');
  AttSinkLblNum[AttSinkLblCount] := num;
  AttSinkLblDefs[AttSinkLblCount] := 1;
  Inc(AttSinkLblCount);
end;

function AttSinkLblName(num, k: Integer): AnsiString;
begin
  Result := '.Latt' + AIntToStr(num) + '_' + AIntToStr(k);
end;

procedure AttEncodeOne;
var mn, base: AnsiString;
    size, nops, i, n, tmpKind, tmpReg, tmpIdx, tmpScale, tmpSize, callProc, savePos: Integer;
    callName: AnsiString;
    movxSrc, movxDst: Integer; movxSigned: Boolean;
    tmpVal, v, tmpGB: Int64;
    strTxt: AnsiString; strN: Integer; strBare: Boolean;
begin
  AttSkipSpace;
  if AttAtSeparator then Exit;

  mn := AttReadWord;
  if mn = '' then Error('C: inline asm template expected an instruction');
  AttSkipSpace;
  { `lock` is a PREFIX, F0, emitted ahead of the instruction it qualifies:
    `lock cmpxchgl %2,(%1)` on one line, or `lock;` / `lock` alone with the
    instruction after the separator (both gas spellings, both in real
    kernels). F0 is a legacy prefix, so it precedes the 66 and REX bytes the
    instruction emits itself. The i386 path renders text lines and has no
    prefix support, so it refuses by name. Gibux SMP: futex and spinlock
    read-modify-writes that race other CPUs. }
  { rep / repe / repz (F3) and repne / repnz (F2): string-instruction
    prefixes, emitted ahead exactly as lock is. `rep stosb` with "+D" and
    "+c" operands is memset in every kernel's string.h (rump repro g14c). }
  if CaseEqual(mn, 'rep') or CaseEqual(mn, 'repe') or CaseEqual(mn, 'repz') or
     CaseEqual(mn, 'repne') or CaseEqual(mn, 'repnz') then
  begin
    { On i386 the prefix and its string op go out as ONE text line, `rep
      stosb`, which asmtext_386 encodes together. }
    if AttSinkText then
    begin
      if AttPeek = ';' then Inc(AttPos);
      AttSkipSpace;
      while (not AttAtEnd) and (AttPeek in [#10, ';']) do begin Inc(AttPos); AttSkipSpace; end;
      if AttAtEnd then Error('C: inline asm template expected an instruction after ' + mn);
      { a string op goes out with its prefix as one line; anything else
        (libgcrypt's `rep;bsfl`, i.e. tzcnt) gets the bare prefix as its
        own line, and the instruction after it is read as usual }
      if (AttPos + 5 <= Length(AttSrc) + 1) and
         (Pos(LowerCase(Copy(AttSrc, AttPos, 4)), 'movs stos lods cmps scas') > 0) then
      begin
        base := AttReadWord;
        AttSkipSpace;
        if not AttAtSeparator then
          Error('C: inline asm on i386: ' + mn + ' ' + base + ' takes no operands');
        AsmAddInlineLine(mn + ' ' + base, 0, 0);
        if AttPeek = ';' then Inc(AttPos);
        Exit;
      end;
      AsmAddInlineLine(mn, 0, 0);
      Exit;
    end;
    if CaseEqual(mn, 'repne') or CaseEqual(mn, 'repnz') then AsmB($F2) else AsmB($F3);
    if AttPeek = ';' then begin Inc(AttPos); Exit; end;
    if AttAtSeparator then Exit;
    mn := AttReadWord;
    if mn = '' then Error('C: inline asm template expected an instruction after rep');
    AttSkipSpace;
  end;
  { The string instructions, operand-less: movs cmps stos lods scas with a
    b/w/l/q suffix. One byte each (A4..AF; the even opcode is the byte form,
    odd the rest), 66 for a word, REX.W for a quad. }
  if AttStringOp(mn) then Exit;
  { .hidden / .internal / .protected <sym>: a VISIBILITY note on a symbol, no
    bytes. NetBSD's __link_set_foreach expands to `__asm__(".hidden
    __stop_link_set_x")` inside a function body (rump repro g21). It is read
    and dropped: in a statically linked image an undefined symbol resolves
    the same either way, which is also how pxx already treats
    __attribute__((visibility("hidden"))) on the declarations beside it. A
    shared library built with pxx would export such a symbol where gcc's
    would not -- the cost of the shortcut, named here. }
  if CaseEqual(mn, '.hidden') or CaseEqual(mn, '.internal') or CaseEqual(mn, '.protected') then
  begin
    if AttSinkText then
      Error('C: inline asm ' + mn + ' is not supported on the i386 path');
    if AttReadWord = '' then
      Error('C: inline asm ' + mn + ' needs a symbol name');
    AttSkipSpace;
    while AttPeek = ',' do
    begin
      Inc(AttPos); AttSkipSpace;
      if AttReadWord = '' then Error('C: inline asm ' + mn + ' needs a symbol name after ,');
      AttSkipSpace;
    end;
    Exit;
  end;
  { .p2align / .balign / .align N[, fill[, max]] inside a routine's template:
    a LOOP-ALIGNMENT hint, no semantics. zstd's decompress loops say
    `__asm__(".p2align 6")` under gcc on x86-64 (zstd_decompress_block.c),
    and the routine was refused, so zstd did not build. It is read and
    dropped: the block's offset in the final section is not known while it
    is encoded (the routine moves under --function-sections), so pxx could
    not honour it anyway, and padding the code changes only its speed. The
    file-scope path (CFileScopeAsm) does pad, where the offset is known.
    Anything but plain numbers is refused as before.
    bug-c-an-alignment-directive-in-inline-asm-refuses-the-routine }
  if CaseEqual(mn, '.p2align') or CaseEqual(mn, '.balign') or CaseEqual(mn, '.align') then
  begin
    AttSkipSpace;
    while not AttAtSeparator do
    begin
      if not (AttPeek in ['0'..'9', 'x', 'X', 'a'..'f', 'A'..'F', ',']) then
        Error('C: inline asm ' + mn + ' takes plain numbers here');
      Inc(AttPos);
      AttSkipSpace;
    end;
    Exit;
  end;
  { .byte N[, N...]: the bytes themselves, as an instruction the reader has
    no mnemonic for. mbedTLS's aesni.c writes every AES-NI and PCLMULQDQ
    instruction so (`.byte 0x66,0x0F,0x38,0xDC,0xC1` is aesenc %xmm1,
    %xmm0), for assemblers older than the instructions. It counts as an
    instruction for the numeric labels' b/f order.
    feature-c-inline-asm-sse-and-aes-ni }
  if CaseEqual(mn, '.byte') then
  begin
    { i386 text path, a template already poisoned (by the .pushsection of
      an alternatives entry, whose `.byte 662b-661b` lengths follow):
      its bytes are dropped with it, so they are not read }
    if AttSinkText and AttPoisonable and (AttUnknown <> '') then
    begin
      AttUnsupported(mn);
      Exit;
    end;
    Inc(AttInstrOrd);
    AttSkipSpace;
    if AttAtSeparator then Error('C: inline asm .byte needs a value');
    repeat
      AttSkipSpace;
      v := AttParseAddExpr;
      if (v < -128) or (v > 255) then
        Error('C: inline asm .byte value ' + AIntToStr(v) + ' does not fit in a byte');
      if AttSinkText then
        AsmAddInlineLine('db %', AsmAddInlineHole(v and $FF), 1)
      else
        AsmB(Integer(v and $FF));
      AttSkipSpace;
      if AttPeek <> ',' then Break;
      Inc(AttPos);
    until False;
    if not AttAtSeparator then
      Error('C: inline asm .byte has trailing text');
    Exit;
  end;
  { .ascii/.asciz/.string "text"[, "text"...]: the characters as bytes
    (.asciz and .string end each with a 0). %N in the text is the operand
    as gcc prints it: a constant as $N, and %cN bare. Linux's
    asm-offsets.c writes every DEFINE() so (`.ascii "->sym %0 val"`), and
    kbuild reads the strings back from the assembly as the offsets header. }
  if CaseEqual(mn, '.ascii') or CaseEqual(mn, '.asciz') or CaseEqual(mn, '.string') then
  begin
    Inc(AttInstrOrd);
    repeat
      AttSkipSpace;
      if AttPeek <> '"' then Error('C: inline asm ' + mn + ' needs a quoted string');
      Inc(AttPos);
      strTxt := '';
      while not AttAtEnd and (AttPeek <> '"') do
      begin
        if AttPeek = '\' then
        begin
          Inc(AttPos);
          case AttPeek of
            'n': strTxt := strTxt + #10;
            't': strTxt := strTxt + #9;
            'r': strTxt := strTxt + #13;
            '0'..'7':
              begin
                v := 0; strN := 0;
                while (strN < 3) and (AttPeek in ['0'..'7']) do
                begin
                  v := v * 8 + Ord(AttPeek) - Ord('0');
                  Inc(AttPos); Inc(strN);
                end;
                strTxt := strTxt + Chr(Integer(v and $FF));
                Dec(AttPos);
              end;
          else
            strTxt := strTxt + AttPeek;
          end;
          Inc(AttPos);
        end
        else if AttExtended and (AttPeek = '%') and (AttPeek2 = '%') then
        begin
          strTxt := strTxt + '%';
          Inc(AttPos, 2);
        end
        else if AttExtended and (AttPeek = '%') and
                (AttIsDigit(AttPeek2) or (AttPeek2 = '[') or (AttPeek2 = 'c')) then
        begin
          Inc(AttPos);
          strBare := AttPeek = 'c';
          if strBare then Inc(AttPos);
          if AttPeek = '[' then strN := AttReadNamedOperand else strN := AttReadOperandNumber;
          if (AttBindKind[strN] <> ATTBIND_IMM) or (AttBindGlob[strN] >= 0) then
            Error('C: inline asm ' + mn + ' prints operand %' + AIntToStr(strN)
                  + ', which needs a plain constant ("i"/"n") operand');
          if not strBare then strTxt := strTxt + '$';
          strTxt := strTxt + AIntToStr(AttBindImm[strN]);
        end
        else
        begin
          strTxt := strTxt + AttPeek;
          Inc(AttPos);
        end;
      end;
      if AttPeek <> '"' then Error('C: inline asm ' + mn + ': the string has no closing quote');
      Inc(AttPos);
      if not CaseEqual(mn, '.ascii') then strTxt := strTxt + #0;
      for strN := 1 to Length(strTxt) do
        if AttSinkText then
          AsmAddInlineLine('db %', AsmAddInlineHole(Ord(strTxt[strN])), 1)
        else
          AsmB(Ord(strTxt[strN]));
      AttSkipSpace;
      if AttPeek <> ',' then Break;
      Inc(AttPos);
    until False;
    if not AttAtSeparator then
      Error('C: inline asm ' + mn + ' has trailing text');
    Exit;
  end;
  { a SEGMENT-OVERRIDE prefix written as its own word, `ds clflush (%0)`
    or `.. ; ds; ..` (Linux's clean_cache_range / clflush_cache_range_opt
    pad clflush with ds to clflushopt's length for the alternative). The
    byte goes out ahead, as for lock. }
  if (Length(mn) = 2) and ((CaseEqual(mn, 'ds') or CaseEqual(mn, 'cs') or CaseEqual(mn, 'es') or
     CaseEqual(mn, 'ss') or CaseEqual(mn, 'fs') or CaseEqual(mn, 'gs'))) then
  begin
    { the i386 text sink: the bare prefix is a line of its own, which
      asmtext_386 encodes as the byte }
    if AttSinkText then
    begin
      if CaseEqual(mn, 'ds') then AsmAddInlineLine('ds', 0, 0)
      else if CaseEqual(mn, 'cs') then AsmAddInlineLine('cs', 0, 0)
      else if CaseEqual(mn, 'es') then AsmAddInlineLine('es', 0, 0)
      else if CaseEqual(mn, 'ss') then AsmAddInlineLine('ss', 0, 0)
      else if CaseEqual(mn, 'fs') then AsmAddInlineLine('fs', 0, 0)
      else AsmAddInlineLine('gs', 0, 0);
    end
    else if CaseEqual(mn, 'ds') then AsmB($3E)
    else if CaseEqual(mn, 'cs') then AsmB($2E)
    else if CaseEqual(mn, 'es') then AsmB($26)
    else if CaseEqual(mn, 'ss') then AsmB($36)
    else if CaseEqual(mn, 'fs') then AsmB($64)
    else AsmB($65);
    if AttPeek = ';' then begin Inc(AttPos); Exit; end;
    if AttAtSeparator then Exit;
    mn := AttReadWord;
    if mn = '' then Error('C: inline asm template expected an instruction after a segment prefix');
    AttSkipSpace;
  end;
  if CaseEqual(mn, 'lock') then
  begin
    if AttSinkText then AsmAddInlineLine('lock', 0, 0) else AsmB($F0);
    if AttPeek = ';' then begin Inc(AttPos); Exit; end;
    if AttAtSeparator then Exit;
    mn := AttReadWord;
    if mn = '' then Error('C: inline asm template expected an instruction after lock');
    AttSkipSpace;
  end;
  if (not AttAtSeparator) and (AttPeek = ':') and AttIsDigit(mn[1]) and
     (Length(mn) <= 9) and (AttReadLabelNum(mn) >= 0) then
  begin
    if AttSinkText then
    begin
      AttSinkLblDefine(AttReadLabelNum(mn));
      AsmAddInlineLine(AttSinkLblName(AttReadLabelNum(mn), AttSinkLblSeen(AttReadLabelNum(mn))) + ':', 0, 0);
      Inc(AttPos);
      Exit;
    end;
    if AttLblCount >= ATT_MAX_LABELS then
      Error('C: inline asm template defines more than '
            + AIntToStr(ATT_MAX_LABELS) + ' local labels');
    AttLblNum[AttLblCount] := AttReadLabelNum(mn);
    AttLblOrd[AttLblCount] := AttInstrOrd;
    AttLblPos[AttLblCount] := AsmBytesCount;
    Inc(AttLblCount);
    Inc(AttPos);
    Exit;
  end;
  { a named label: in an x86-64 object it becomes a symbol at its code
    offset (AsmBlitBuffered, then an alias in the object writer). Linux's
    alternative.c takes the address of `int3_selftest_ip:` through an
    `extern void int3_selftest_ip(void)`. Jumps to it from the template
    are not resolved. }
  if (not AttAtSeparator) and (AttPeek = ':') and EmitObjMode and (not EmitSharedMode) and
     (TargetArch = TARGET_X86_64) and (not AttSinkText) and (mn[1] <> '.') then
  begin
    if Length(AttNamedLblName) <= AttNamedLblCount then
    begin
      SetLength(AttNamedLblName, AttNamedLblCount + 8);
      SetLength(AttNamedLblPos, AttNamedLblCount + 8);
    end;
    AttNamedLblName[AttNamedLblCount] := mn;
    AttNamedLblPos[AttNamedLblCount] := AsmBytesCount;
    Inc(AttNamedLblCount);
    Inc(AttPos);
    Exit;
  end;
  if (not AttAtSeparator) and (AttPeek = ':') then
    Error('C: inline asm template defines the label "' + mn
          + '", which is not supported — only numeric local labels are');
  Inc(AttInstrOrd);
  AsmRipFixPos := -1;
  AttInstrStart := AsmBytesCount;
  if (mn[1] = '.') and (CaseEqual(mn, '.code32') or CaseEqual(mn, '.code64')) then
  begin
    if AttSinkText then
      Error('C: inline asm template switches to ' + mn + ', which the i386 path does not support');
    if not AttAtSeparator then Error('C: inline asm template has trailing text after ' + mn);
    AttCode32 := CaseEqual(mn, '.code32');
    Exit;
  end;
  if AttCode32 and AttCode32Special(mn) then Exit;
  { `call %c[old]` / `call %P1` of a "i"(fn) operand (Linux's
    alternative_call): a placeholder of the call's own length, replaced at
    the blit by the call the compiler emits for fn (AsmProcFix*) }
  { `call NAME` of a function this unit declares (Linux's
    ALTERNATIVE("call __sw_hweight64", ...), `call rep_movs_alternative`):
    the same placeholder, the callee found by name }
  callProc := -1;
  if (CaseEqual(mn, 'call') or CaseEqual(mn, 'callq')) and
     (AttIsAlpha(AttPeek) or (AttPeek = '_')) and (AttPeek <> '%') then
  begin
    savePos := AttPos;
    callName := AttReadWord;
    { `call __put_user_%c[size]` (uaccess.h's do_put_user_call): an "i"
      operand's value is part of the name }
    while (AttPeek = '%') and (AttPeek2 = 'c') and AttExtended do
    begin
      Inc(AttPos, 2);
      if AttPeek = '[' then n := AttReadNamedOperand else n := AttReadOperandNumber;
      if (AttBindKind[n] <> ATTBIND_IMM) or (AttBindGlob[n] >= 0) or (AttBindProc[n] >= 0) then
      begin
        callName := '';
        Break;
      end;
      callName := callName + AIntToStr(AttBindImm[n]) + AttReadWord;
    end;
    AttSkipSpace;
    if AttAtSeparator and (callName <> '') then callProc := FindProc(callName);
    if callProc < 0 then AttPos := savePos;
  end;
  if (callProc >= 0) or ((CaseEqual(mn, 'call') or CaseEqual(mn, 'callq')) and (AttPeek = '%') and
     (AttPeek2 in ['c', 'P', 'p'])) then
  begin
    if callProc < 0 then
    begin
      Inc(AttPos, 2);
      if AttPeek = '[' then n := AttReadNamedOperand else n := AttReadOperandNumber;
      if (AttBindKind[n] <> ATTBIND_IMM) or (AttBindProc[n] < 0) then
        Error('C: inline asm template calls operand %' + AIntToStr(n)
              + ', which is not a function ("i"(fn))');
      callProc := AttBindProc[n];
    end;
    n := callProc;
    if AsmProcFixCount >= Length(AsmProcFixPos) then
    begin
      SetLength(AsmProcFixPos, AsmProcFixCount * 2 + 16);
      SetLength(AsmProcFixLen, AsmProcFixCount * 2 + 16);
      SetLength(AsmProcFixProc, AsmProcFixCount * 2 + 16);
    end;
    AsmProcFixPos[AsmProcFixCount] := AsmBytesCount;
    AsmProcFixProc[AsmProcFixCount] := n;
    { 5: E8 rel32, a body here or a replacement section; 6: addr32 call, as
      the object writer spells a call to an external }
    if AttRegionEncode or not ProcExternal[n] then AsmProcFixLen[AsmProcFixCount] := 5
    else AsmProcFixLen[AsmProcFixCount] := 6;
    if AsmProcFixLen[AsmProcFixCount] = 6 then AsmB($67);
    AsmB($E8); AsmB(0); AsmB(0); AsmB(0); AsmB(0);
    Inc(AsmProcFixCount);
    AttSkipSpace;
    if not AttAtSeparator then Error('C: inline asm template: text after a call');
    Exit;
  end;

  if AttX87(mn) then
  begin
    AttNoteRipFix;
    Exit;
  end;

  { A zero-operand instruction is passed through unchanged: cmc, nop, ret and
    friends carry no AT&T suffix, so the base list must not see them.

    THROUGH THE SEAM, like every other instruction. This line called AsmDispatch
    directly for one day and it was the second path that stayed broken: on i386
    that encodes x86-64 bytes into AsmBytes, which that target's codegen never
    reads because it replays LINES -- so `cpuid` compiled with no diagnostic and
    executed as nothing, and busybox's powertop.c came back with a zeroed CPU.
    Caught by test/casm_gnu_operands_i386.c's cpuid row against gcc -m32; a row
    that only checked the four TUs compiled would have called it done. }
  if AttAtSeparator then
  begin
    if not AttEmitInstr(mn, 0) then
    begin
      AttUnsupported(mn);
      Exit;
    end;
    AttNoteRipFix;
    Exit;
  end;

  { `ljmpl *%0` / `lcalll *%0`: the far forms take only memory, and the
    star is spelling; the operand is read as usual (AsmEncode's ljmp) }
  if (not AttSinkText) and
     ((Length(mn) >= 4) and (CaseEqual(Copy(mn, 1, 4), 'ljmp')) or
      (Length(mn) >= 5) and CaseEqual(Copy(mn, 1, 5), 'lcall')) and (AttPeek = '*') then
  begin
    if CaseEqual(mn, 'ljmpq') or CaseEqual(mn, 'lcallq') then
      Error('C: inline asm ' + mn + ': gas has no q form of a far jump or call');
    if CaseEqual(mn, 'ljmpw') or CaseEqual(mn, 'lcallw') then AsmB($66);
    Inc(AttPos);
    AttSkipSpace;
  end;
  { An INDIRECT call or jump through a 64-bit register, `callq *%rax` /
    `jmp *%r11` (GRUB's lib/i386/backtrace.c): FF /2 and FF /4, REX.B for
    r8-r15. Only the register form; a memory operand is refused by name.
    bug-c-inline-asm-indirect-call-div-and-tied-earlyclobber }
  { i386: a FAR call or jump through memory, `lcallw *%0` (Linux's setup,
    pm.c's realmode_switch_hook): the m16:16 or m16:32 pointer, FF /3 or
    FF /5, with 66 for the w forms. }
  if AttSinkText and (AttPeek = '*') and
     (CaseEqual(mn, 'lcall') or CaseEqual(mn, 'lcallw') or CaseEqual(mn, 'lcalll') or
      CaseEqual(mn, 'ljmp') or CaseEqual(mn, 'ljmpw') or CaseEqual(mn, 'ljmpl')) then
  begin
    Inc(AttPos);
    AttSkipSpace;
    AttParseOperand(0);
    if (AsmOpKind[0] <> AOP_MEM) and (AsmOpKind[0] <> AOP_MEMR) then
      Error('C: inline asm on i386: ' + mn + ' * takes a memory operand');
    AttSkipSpace;
    if not AttAtSeparator then
      Error('C: inline asm template has trailing text after ' + mn);
    AttSizeAny := True;
    AsmAddInlineLine(mn + ' ' + AttRender386(0), 0, 0);
    AttSizeAny := False;
    Exit;
  end;
  if (CaseEqual(mn, 'call') or CaseEqual(mn, 'callq') or CaseEqual(mn, 'calll') or
      CaseEqual(mn, 'jmp') or CaseEqual(mn, 'jmpq') or CaseEqual(mn, 'jmpl')) and (AttPeek = '*') then
  begin
    { i386: `calll *%eax` (GRUB's backtrace.c, 32-bit arm) as the text line
      `call eax`, which asmtext_386 encodes FF /2 (and jmp FF /4). }
    if AttSinkText then
    begin
      Inc(AttPos);
      AttSkipSpace;
      AttParseOperand(0);
      if (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 4) then
        Error('C: inline asm on i386: indirect ' + mn + ' takes only a 32-bit register');
      AttSkipSpace;
      if not AttAtSeparator then
        Error('C: inline asm template has trailing text after ' + mn);
      if (mn[1] = 'c') or (mn[1] = 'C') then
        AsmAddInlineLine('call ' + AttRender386(0), 0, 0)
      else
        AsmAddInlineLine('jmp ' + AttRender386(0), 0, 0);
      Exit;
    end;
    if CaseEqual(mn, 'calll') or CaseEqual(mn, 'jmpl') then
      Error('C: inline asm ' + mn + ' is 32-bit code; x86-64 calls through a 64-bit register');
    Inc(AttPos);
    AttSkipSpace;
    AttParseOperand(1);
    if (AsmOpKind[1] <> AOP_REG) or (AsmOpSize[1] <> 8) then
      Error('C: inline asm indirect ' + mn + ' takes only a 64-bit register'
            + ' (`*%reg`); a memory operand is not supported');
    AttSkipSpace;
    if not AttAtSeparator then
      Error('C: inline asm template has trailing text after ' + mn);
    if AsmOpReg[1] >= 8 then AsmB($41);
    AsmB($FF);
    if (mn[1] = 'c') or (mn[1] = 'C') then
      AsmB($D0 or (AsmOpReg[1] and 7))
    else
      AsmB($E0 or (AsmOpReg[1] and 7));
    Exit;
  end;

  { jmp / jcc to a numeric local label: always the rel32 form (E9, 0F 8x),
    so no relaxation is needed and the displacement is patched like any
    other label reference -- relative to the end of the instruction. }
  { `call Nb` too (E8 rel32): mbedTLS's key expansion calls a helper that
    sits inside the same template and returns with `ret`. }
  if (CaseEqual(mn, 'jmp') or CaseEqual(mn, 'call') or
      (AsmStartsWith(mn, 'j') and (AsmCC(AsmTail(mn, 1)) >= 0))) and
     AttIsDigit(AttPeek) then
  begin
    if AttSinkText and CaseEqual(mn, 'call') then
      Error('C: inline asm template calls a local label, which the i386'
            + ' path does not support');
    i := 0;
    while AttIsDigit(AttPeek) do
    begin
      i := i * 10 + (Ord(AttPeek) - Ord('0'));
      Inc(AttPos);
    end;
    if not ((AttPeek = 'f') or (AttPeek = 'b')) then
      Error('C: inline asm template branch target must be a local label'
            + ' written Nf or Nb');
    AttPendLblFwd := AttPeek = 'f';
    AttPendLblNum := i;
    Inc(AttPos);
    AttSkipSpace;
    if not AttAtSeparator then
      Error('C: inline asm template has trailing text after ' + mn);
    if AttSinkText then
    begin
      { rel32 like the byte path (asmtext_386: `near`) }
      if AttPendLblFwd then
        AsmAddInlineLine(mn + ' near ' + AttSinkLblName(AttPendLblNum, AttSinkLblSeen(AttPendLblNum) + 1), 0, 0)
      else
      begin
        if AttSinkLblSeen(AttPendLblNum) = 0 then
          Error('C: inline asm template branches back to local label ' + AIntToStr(AttPendLblNum) + ', which it has not defined');
        AsmAddInlineLine(mn + ' near ' + AttSinkLblName(AttPendLblNum, AttSinkLblSeen(AttPendLblNum)), 0, 0);
      end;
      Exit;
    end;
    if CaseEqual(mn, 'jmp') then
      AsmB($E9)
    else if CaseEqual(mn, 'call') then
      AsmB($E8)
    else
    begin
      AsmB($0F);
      AsmB($80 or AsmCC(AsmTail(mn, 1)));
    end;
    AsmRipFixPos := AsmBytesCount;
    AsmB(0); AsmB(0); AsmB(0); AsmB(0);
    AttNoteRipFix;
    Exit;
  end;

  movxSrc := 0;
  if AttMovxSpelling(mn, movxSrc, movxDst, movxSigned) then
  begin
    if not movxSigned then base := 'movzx'
    else if movxSrc = 4 then base := 'movsxd'
    else base := 'movsx';
    size := 0;
  end
  else if not AttSplitMnemonic(mn, base, size) then
  begin
    AttUnsupported(mn);
    Exit;
  end;

  { Cleared per INSTRUCTION, which is what makes the flag safe to read from
    AsmPrefixAndREX without knowing how many operands this instruction has:
    a high-byte operand in one instruction can never colour the next. }
  AsmHigh8Operand := False;
  AttSegPfx := 0;
  nops := 0;
  while not AttAtSeparator do
  begin
    if nops >= 4 then
      Error('C: inline asm template has more than 4 operands: ' + mn);
    AttParseOperand(nops);
    Inc(nops);
    AttSkipSpace;
    if AttPeek = ',' then begin Inc(AttPos); AttSkipSpace; end
    else Break;
  end;
  AttSkipSpace;
  if not AttAtSeparator then
    Error('C: inline asm template has trailing text after the operands of ' + mn);

  { AT&T writes `op src, dst`; asmenc's slot 0 is the DESTINATION. Reverse the
    whole list -- this is the single point where operand order is converted,
    and it is why nothing downstream needs to know which syntax it came from. }
  for i := 0 to (nops div 2) - 1 do
  begin
    tmpKind := AsmOpKind[i];   tmpReg := AsmOpReg[i];
    tmpSize := AsmOpSize[i];   tmpVal := AsmOpVal[i];
    tmpIdx := AsmOpIndex[i];   tmpScale := AsmOpScale[i];
    AsmOpKind[i] := AsmOpKind[nops-1-i];   AsmOpReg[i] := AsmOpReg[nops-1-i];
    AsmOpSize[i] := AsmOpSize[nops-1-i];   AsmOpVal[i] := AsmOpVal[nops-1-i];
    AsmOpIndex[i] := AsmOpIndex[nops-1-i]; AsmOpScale[i] := AsmOpScale[nops-1-i];
    AsmOpKind[nops-1-i] := tmpKind;   AsmOpReg[nops-1-i] := tmpReg;
    AsmOpSize[nops-1-i] := tmpSize;   AsmOpVal[nops-1-i] := tmpVal;
    AsmOpIndex[nops-1-i] := tmpIdx;   AsmOpScale[nops-1-i] := tmpScale;
    tmpGB := AsmOpGBase[i]; AsmOpGBase[i] := AsmOpGBase[nops-1-i]; AsmOpGBase[nops-1-i] := tmpGB;
    tmpGB := AsmOpGBaseOf[i]; AsmOpGBaseOf[i] := AsmOpGBaseOf[nops-1-i]; AsmOpGBaseOf[nops-1-i] := tmpGB;
  end;

  { The suffix is the ONLY size information when no operand is a register --
    `sbbq $0, 2*8(%0)` is a memory/immediate pair, and without the q it would
    encode as a dword (AsmOpSizeOf's documented fallback). Push it onto the
    memory operands, which is where AsmOpSizeOf looks. A register operand that
    disagrees with the suffix is a mistake in the template, not something to
    paper over. }
  { in/out carry their width on the DATA register (al/ax/eax) and take the
    port in dx whatever the suffix says, so the suffix-vs-register check below
    would refuse `outb %al, %dx` for the dx it is required to name. }
  { `movq` with an xmm operand is SSE2's 64-bit move, not mov + q: gas reads
    it so (`movq 16(%1), %%xmm1`, `movq %%xmm1, (%0)` in mbedTLS's aesni.c),
    and the suffix check below would refuse the 128-bit register. }
  if CaseEqual(base, 'mov') and (size = 8) then
    for i := 0 to nops - 1 do
      if (AsmOpKind[i] = AOP_REG) and (AsmOpSize[i] = 16) then
      begin
        base := 'movq';
        size := 0;
        Break;
      end;
  if movxSrc <> 0 then
  begin
    if (nops <> 2) or (AsmOpKind[0] <> AOP_REG) then
      Error('C: inline asm template writes ' + mn + ' without a register destination');
    if AsmOpSize[0] <> movxDst then
      Error('C: inline asm template writes ' + mn + ' with a '
            + AIntToStr(AsmOpSize[0] * 8) + '-bit destination');
    if AsmOpKind[1] = AOP_REG then
    begin
      if AsmOpSize[1] <> movxSrc then
        Error('C: inline asm template writes ' + mn + ' with a '
              + AIntToStr(AsmOpSize[1] * 8) + '-bit source');
    end
    else
      AsmOpSize[1] := movxSrc;
  end;
  if CaseEqual(base,'in') or CaseEqual(base,'out') then size := 0;
  if size <> 0 then
    for i := 0 to nops - 1 do
    begin
      if (AsmOpKind[i] = AOP_MEMR) and (AsmOpSize[i] = 0) then AsmOpSize[i] := size;
      { a named global, `sym(%rip)` or `%a` of "i"(&var): its width is the
        suffix too. Without it `testb $1, %a[cap_byte]` (_static_cpu_has)
        encoded as testl, a 4-byte read. }
      if (AsmOpKind[i] = AOP_GLOBAL) and (AsmOpSize[i] = 0) then AsmOpSize[i] := size;
      { An `"m"` operand reaches here as AOP_MEM carrying its C type's width.
        The suffix still wins: `movl %7` on a wider slot is the template asking
        for a dword, and AsmOpSizeOf reads AOP_MEM before it reads anything
        else, so leaving the type's width in place would silently encode the
        wrong size. A register that disagrees is still an error below --
        a register NAMES its width, a frame slot does not. }
      if AsmOpKind[i] = AOP_MEM then AsmOpSize[i] := size;
      { A shift or rotate COUNT is %cl whatever the suffix says (`roll %cl,
        %0`): the count register has no width of its own to agree with.
        After the reversal above it is slot 1. }
      if (i = 1) and (AsmOpKind[i] = AOP_REG) and (AsmOpReg[i] = 1)
         and (AsmOpSize[i] = 1)
         and (CaseEqual(base,'shl') or CaseEqual(base,'sal')
              or CaseEqual(base,'shr') or CaseEqual(base,'sar')
              or CaseEqual(base,'rol') or CaseEqual(base,'ror')) then
        Continue;
      { shld/shrd's count is the third operand after the reversal (`shrdq
        %%cl, %1, %0` in libgcc's soft-fp, gcc 14) }
      if (i = 2) and (nops = 3) and (AsmOpKind[i] = AOP_REG) and (AsmOpReg[i] = 1)
         and (AsmOpSize[i] = 1)
         and (CaseEqual(base,'shld') or CaseEqual(base,'shrd')) then
        Continue;
      { the suffix of cvtsi2sdl / cvttsd2siq names the GP side's width;
        the xmm side is the other operand and has its own }
      if (AsmOpKind[i] = AOP_REG) and (AsmOpSize[i] = 16) and
         (CaseEqual(base,'cvtsi2sd') or CaseEqual(base,'cvtsi2ss') or
          CaseEqual(base,'cvttsd2si') or CaseEqual(base,'cvttss2si') or
          CaseEqual(base,'cvtsd2si') or CaseEqual(base,'cvtss2si')) then
        Continue;
      if (AsmOpKind[i] = AOP_REG) and (AsmOpSize[i] <> size) then
      begin
        { poisonable like an unknown word: `popl %0` of a 64-bit register
          sits in Linux's 32-bit-only branch after `return` }
        if AttPoisonable then
        begin
          AttUnsupported(mn + ' with a ' + AIntToStr(AsmOpSize[i] * 8) + '-bit register');
          Exit;
        end;
        Error('C: inline asm template writes ' + mn + ' with a '
              + AIntToStr(AsmOpSize[i] * 8) + '-bit register');
      end;
    end;

  { movabs $imm64, %r64: the mov encoder already picks B8+r imm64 whenever
    the value needs it (and the shorter C7 form when it does not, with the
    same result). The moffs form (movabs addr, %al/%rax) is not a template
    shape anything has asked for. }
  if CaseEqual(base,'movabs') then
  begin
    if (nops <> 2) or (AsmOpKind[0] <> AOP_REG) or (AsmOpKind[1] <> AOP_IMM) then
      Error('C: inline asm template uses movabs other than $imm, %reg: ' + mn);
    base := 'mov';
  end;
  { gas drops an override that names the default segment: ss for a bp/sp
    base (or the frame slot), ds for anything else }
  if AttSegPfx <> 0 then
    for i := 0 to nops - 1 do
      if (AsmOpKind[i] = AOP_MEMR) or (AsmOpKind[i] = AOP_MEM) or (AsmOpKind[i] = AOP_GLOBAL) then
      begin
        if (AsmOpKind[i] = AOP_MEM) or ((AsmOpKind[i] = AOP_MEMR) and
           ((AsmOpReg[i] = 4) or (AsmOpReg[i] = 5))) then v := $36 else v := $3E;
        if AttSegPfx = v then AttSegPfx := 0;
        Break;
      end;
  if AttSegPfx <> 0 then
  begin
    { the i386 text sink writes the override as a line of its own, the bare
      prefix mnemonic (`fs`), which asmtext_386 encodes as the prefix byte
      before the next line's instruction: Linux's 16-bit setup code reads
      and writes through %fs and %gs (boot.h rdfs8/wrgs32) }
    if AttSinkText then
    begin
      if (AsmOpKind[0] <> AOP_MEMR) and (AsmOpKind[0] <> AOP_MEM) and
         ((nops < 2) or ((AsmOpKind[1] <> AOP_MEMR) and (AsmOpKind[1] <> AOP_MEM))) then
        Error('C: inline asm on i386 writes a segment override only on a memory operand');
      case AttSegPfx of
        $26: AsmAddInlineLine('es', 0, 0);
        $2E: AsmAddInlineLine('cs', 0, 0);
        $36: AsmAddInlineLine('ss', 0, 0);
        $3E: AsmAddInlineLine('ds', 0, 0);
        $64: AsmAddInlineLine('fs', 0, 0);
      else AsmAddInlineLine('gs', 0, 0);
      end;
    end
    else
      AsmB(AttSegPfx);
  end;
  { i386: `pushw %es` / `popw %es` keep their width in the mnemonic, as a
    segment register operand has none (Linux's setup video.c) }
  if AttSinkText and (nops = 1) and (AsmOpKind[0] = AOP_SREG) and (size = 2) and
     (CaseEqual(base, 'push') or CaseEqual(base, 'pop')) then
    base := base + 'w';
  if not AttEmitInstr(base, nops) then
  begin
    AttUnsupported(mn);
    Exit;
  end;
  AttNoteRipFix;
end;

{ ---- the whole template ---------------------------------------------------

  Encodes into AsmBytes exactly as AsmParseBody does, so the AN_ASM /
  IR_ASM node this produces is indistinguishable at codegen from a Pascal
  block: startOff and len name a span the blit loop copies. }
{ An extended template's assembler dialect alternatives, `{att|intel}`: the
  first is AT&T's, the one read here (gcc's longlong.h: `add{q} {%5,%1|%1,%5}`).
  `%{`, `%|` and `%}` are those characters themselves, as they are after the
  choice; an operand's `%` before any other character is left alone. }
function AttPickDialect(const tpl: AnsiString): AnsiString;
var i, alt: Integer; inAlt: Boolean; c: Char;
begin
  Result := '';
  if Pos('{', tpl) = 0 then begin Result := tpl; Exit; end;
  i := 1; inAlt := False; alt := 0;
  while i <= Length(tpl) do
  begin
    c := tpl[i];
    if (c = '%') and (i < Length(tpl)) then
    begin
      if (not inAlt) or (alt = 0) then
      begin
        if (tpl[i + 1] <> '{') and (tpl[i + 1] <> '|') and (tpl[i + 1] <> '}') then Result := Result + c;
        Result := Result + tpl[i + 1];
      end;
      Inc(i, 2);
      Continue;
    end;
    if (c = '{') and not inAlt then begin inAlt := True; alt := 0; end
    else if (c = '|') and inAlt then Inc(alt)
    else if (c = '}') and inAlt then inAlt := False
    else if (not inAlt) or (alt = 0) then Result := Result + c;
    Inc(i);
  end;
  if inAlt then Error('C: inline asm template has a dialect alternative { without its }');
end;

{ Encode `tpl` into AsmBytes. The operand bindings must already be set by the
  caller (AttResetBindings + AttBindOperand), because a `%N` is resolved during
  this call and there is no later pass that could fix one up. }
procedure AttEncodeTemplate(const tpl: AnsiString; isExt: Boolean;
                            var startOff, len: Integer);
var nlI, nlKeep: Integer;   { the named labels kept, see below }
    stmtAt, stmtFix, stmtNoted: Integer;
begin
  if isExt then AttSrc := AttPickDialect(tpl) else AttSrc := tpl;
  AttPos := 1;
  AttExtended := isExt;
  AttMaxOpnd := -1;
  { Same span rule as AttBeginBlock/AttEndBlock, and for the same reason: the
    counter this walks is whichever one the target's sink is filling. }
  AttBeginBlock(startOff);
  AttInstrOrd := 0;
  AttLblCount := 0;
  AttSinkLblCount := 0;
  { The named labels of an EARLIER template whose bytes are not blitted yet
    stay: they are made aliases when their bytes are (the loop after the
    blit), and a template encoded in between (alternative.c's BUG_ON after
    `int3_selftest_ip:`, encoded before the label's bytes went out) reset the
    table, so the label never became a symbol and vmlinux had an undefined
    int3_selftest_ip (boot attempt 18). Consumed entries (name '') and any
    at or past this template's start (bytes rolled back and reused) go. }
  nlKeep := 0;
  for nlI := 0 to AttNamedLblCount - 1 do
    if (AttNamedLblName[nlI] <> '') and (AttNamedLblPos[nlI] < startOff) then
    begin
      AttNamedLblName[nlKeep] := AttNamedLblName[nlI];
      AttNamedLblPos[nlKeep] := AttNamedLblPos[nlI];
      Inc(nlKeep);
    end;
  AttNamedLblCount := nlKeep;
  AttFixCount := 0;
  AsmRipFixPos := -1;
  AttCode32 := False;
  EncAsmRipForm := (TargetArch = TARGET_X86_64) and not AttSinkText;
  AttSkipSeparators;
  while not AttAtEnd do
  begin
    { a statement whose path does not end in AttNoteRipFix (the indirect
      `call *%[op]`) still gives its global operands the instruction's span,
      which the rip-relative addend is measured from (AsmBlitBuffered) }
    stmtAt := AsmBytesCount; stmtFix := AsmGlobFixCount; stmtNoted := AttRipNoted;
    AttEncodeOne;
    if AttRipNoted = stmtNoted then
      for nlI := stmtFix to AsmGlobFixCount - 1 do
      begin
        AttGlobFixInsnAt[nlI] := stmtAt;
        AttGlobFixInsnEnd[nlI] := AsmBytesCount;
      end;
    AttSkipSeparators;
  end;
  EncAsmRipForm := False;
  if AttCode32 then
    Error('C: inline asm template ends in .code32; it must switch back with .code64');
  AttResolveLabels;
  AttEndBlock(startOff, len);
end;

{ ---- the moves that bind operands to their pinned registers ----------------

  An operand's value lives in an ordinary compiler-made local, written and read
  by ordinary C assignments the parser synthesises around this block. All the
  asm has to do is move between that local's frame slot and the pinned
  register, which AOP_MEM already means: `[rbp+disp32]`, exactly the form
  AsmParseOperand builds for a named Pascal local. So the prologue and epilogue
  go through the SAME encoder as everything else, and no new IR node, no
  codegen change and no register allocator is involved.

  This is what makes pinning cheap here. The registers are chosen at parse
  time, so the choice reaches AsmBytes; nothing is live in a register across a
  statement boundary in this compiler, so nothing has to be saved first. }
{ push/pop one register, at the target's stack width. Used to bracket a block
  that a FIXED-register constraint forced onto a register the caller expects to
  survive -- `cpuid` writes ebx and busybox procps/powertop.c asks for it by
  name, so there is nothing to re-choose. Everything inside the block addresses
  memory through the FRAME pointer, so moving the stack pointer between the
  push and the pop changes no operand. }
procedure AttEmitPushPop(regNum: Integer; doPush: Boolean);
var i: Integer;
begin
  for i := 0 to 3 do
  begin
    AsmOpKind[i] := AOP_NONE; AsmOpReg[i] := 0; AsmOpSize[i] := 0;
    AsmOpVal[i] := 0; AsmOpIndex[i] := -1; AsmOpScale[i] := 1;
  end;
  AsmHigh8Operand := False;   { these build operands without the operand loop }
  AsmOpKind[0] := AOP_REG;
  AsmOpReg[0] := regNum;
  AsmOpSize[0] := TARGET_PTR_SIZE;
  if doPush then
  begin
    if not AttEmitInstr('push', 1) then
      Error('C: inline asm could not encode the save of a callee-saved register');
  end
  else if not AttEmitInstr('pop', 1) then
    Error('C: inline asm could not encode the restore of a callee-saved register');
end;

procedure AttEmitFrameMove(regNum, size, frameOff: Integer; load: Boolean);
var i: Integer;
begin
  for i := 0 to 3 do
  begin
    AsmOpKind[i] := AOP_NONE; AsmOpReg[i] := 0; AsmOpSize[i] := 0;
    AsmOpVal[i] := 0; AsmOpIndex[i] := -1; AsmOpScale[i] := 1;
  end;
  AsmHigh8Operand := False;   { these build operands without the operand loop }
  if load then
  begin
    AsmOpKind[0] := AOP_REG;  AsmOpReg[0] := regNum; AsmOpSize[0] := size;
    AsmOpKind[1] := AOP_MEM;  AsmOpVal[1] := frameOff; AsmOpSize[1] := size;
  end
  else
  begin
    AsmOpKind[0] := AOP_MEM;  AsmOpVal[0] := frameOff; AsmOpSize[0] := size;
    AsmOpKind[1] := AOP_REG;  AsmOpReg[1] := regNum; AsmOpSize[1] := size;
  end;
  if not AttEmitInstr('mov', 2) then
    Error('C: inline asm could not encode an operand move');
end;

{ Open a block: the caller emits its own prologue moves, then the template,
  then its epilogue moves, and closes with AttEndBlock to get the span. }
{ Encode a template that is already inside an open block (bindings set). }
procedure AttEncodeTemplateInner(const tpl: AnsiString; isExt: Boolean);
var ignoreStart, ignoreLen: Integer;
begin
  AttEncodeTemplate(tpl, isExt, ignoreStart, ignoreLen);
end;

{ Copy AsmBytes[start .. start+len-1] into the code at CodeLen -- the one blit
  for buffered x86 asm, used by IR_ASM (an inline-asm statement) and by C's
  file-scope asm.

  A global-var operand's four placeholder bytes become the real EmitGlobRef,
  which on x86-64 rewrites the buffered absolute form (ModRM 04, SIB 25,
  disp32) into the rip-relative one (ModRM 05, disp32): ONE BYTE SHORTER. The
  template's label displacements were resolved against the buffered layout,
  so a `call 2f` / `jne 1b` / `1f(%rip)` that crosses such an operand pointed
  a byte past its label. Each code offset is recorded as the copy goes, and
  every label displacement inside the span is written again from the final
  layout. The operand stays rip-relative, which an object linked into a PIE
  needs. bug-c-an-asm-label-past-a-rip-relative-global-lands-one-byte-late }
procedure CBakeAddReloc(pos, kind, target: Integer; addend: Int64); forward;   { ir.inc }
procedure CFsaAlias(const a, b: AnsiString); forward;   { cparser.inc }

procedure AsmBlitBuffered(start, len: Integer);
var i, q, k: Integer;
    found: Boolean;
    at: array of Integer;   { at[i] = code offset of AsmBytes[start+i]; at[len] = the end }
begin
  SetLength(at, len + 1);
  i := 0;
  while i < len do
  begin
    at[i] := CodeLen;
    found := False;
    for q := 0 to AsmProcFixCount - 1 do
      if (AsmProcFixPos[q] = start + i) and (AsmProcFixProc[q] >= 0) then
      begin
        k := CodeLen;
        { an external: the bare 6-byte call through its slot (the object
          writer makes it addr32 call rel32); the template owns the stack,
          as gcc's does, so none of EmitCallProc's realignment }
        if ProcExternal[AsmProcFixProc[q]] then
          EmitExternalIndirectCall(RegisterExternal(AsmProcFixProc[q]))
        else
          EmitCallProc(AsmProcFixProc[q]);
        if CodeLen - k <> AsmProcFixLen[q] then
          Error('C: inline asm call to ' + Procs[AsmProcFixProc[q]].Name + ' came out '
                + AIntToStr(CodeLen - k) + ' bytes, its placeholder ' + AIntToStr(AsmProcFixLen[q]));
        for k := 1 to AsmProcFixLen[q] - 1 do
          if i + k < len then at[i + k] := CodeLen;
        Inc(i, AsmProcFixLen[q]);
        found := True;
        Break;
      end;
    if found then Continue;
    for q := 0 to AsmGlobFixCount - 1 do
      if AsmGlobFix[q].AsmOff = start + i then
      begin
        GlobRefForceAbs := AsmGlobFix[q].Abs32;
        { the encoder wrote rm=101 already (EncAsmRipForm): the bytes after
          the displacement, from the instruction's end, make the addend }
        if (not AsmGlobFix[q].Abs32) and AsmGlobFixRip[q] and (AttGlobFixInsnEnd[q] >= start + i + 4) then
          GlobRefRipTrail := AttGlobFixInsnEnd[q] - (start + i + 4);
        { rm=101 with no trail would be written absolute over a rip-relative
          operand: a wrong address and no diagnostic }
        if (not AsmGlobFix[q].Abs32) and AsmGlobFixRip[q] and (GlobRefRipTrail < 0) then
          Error('internal: an inline asm global operand is rip-relative with no instruction end recorded');
        EmitGlobRef(AsmGlobFix[q].BSSoff);
        GlobRefRipTrail := -1;
        GlobRefForceAbs := False;
        if (AsmGlobFixBase[q] >= 0) and (AsmGlobFixBase[q] <> AsmGlobFix[q].BSSoff) then
          GlobFixBase[GlobFixCount - 1] := AsmGlobFixBase[q];
        found := True;
      end;
    if found then
    begin
      { the four placeholder bytes have no code offset of their own; nothing
        measures from inside an operand }
      for k := 1 to 3 do
        if i + k < len then at[i + k] := CodeLen;
      Inc(i, 4);
    end
    else
    begin
      EmitB(AsmBytes[start + i]);
      Inc(i);
    end;
  end;
  at[len] := CodeLen;
  { named labels in these bytes: an alias at the routine plus the offset.
    A second copy of the routine (an inlined one) would define the name
    twice, as gas would refuse; the first one stays. }
  for k := 0 to AttNamedLblCount - 1 do
    if (AttNamedLblPos[k] >= start) and (AttNamedLblPos[k] <= start + len) and
       (AttNamedLblName[k] <> '') then
    begin
      if CurBodyProc < 0 then
        Error('C: inline asm: the label ' + AttNamedLblName[k] + ' is outside a function');
      found := False;
      for q := 0 to CFsaAliasCount - 1 do
        if CFsaAliasName[q] = AttNamedLblName[k] then found := True;
      if not found then
      begin
        CFsaAlias(AttNamedLblName[k], Procs[CurBodyProc].Name);
        CFsaAliasProc[CFsaAliasCount - 1] := CurBodyProc;
        CFsaAliasOff[CFsaAliasCount - 1] := at[AttNamedLblPos[k] - start] - Procs[CurBodyProc].BodyAddr;
      end;
      AttNamedLblName[k] := '';
    end;
  { another section's `.long Nb - .` into this code (CAsmEncodeSectioned) }
  for k := 0 to AsmSecPendCount - 1 do
    if (AsmSecPendAbs[k] >= start) and (AsmSecPendAbs[k] <= start + len) and
       (AsmSecPendData[k] >= 0) then
    begin
      if CurBodyProc < 0 then
        Error('C: inline asm: a section entry names a label outside a function');
      CBakeAddReloc(AsmSecPendData[k], CDR_PROC, CurBodyProc,
                    at[AsmSecPendAbs[k] - start] - Procs[CurBodyProc].BodyAddr + AsmSecPendAdj[k]);
      CDRPc32[CDRCount - 1] := True;
      AsmSecPendData[k] := -1;
    end;
  for k := 0 to AsmLblFixCount - 1 do
    if (AsmLblFixPos[k] >= start) and (AsmLblFixPos[k] < start + len) and
       (AsmLblFixEnd[k] >= start) and (AsmLblFixEnd[k] <= start + len) and
       (AsmLblFixTgt[k] >= start) and (AsmLblFixTgt[k] <= start + len) then
      Patch32(at[AsmLblFixPos[k] - start],
              at[AsmLblFixTgt[k] - start] - at[AsmLblFixEnd[k] - start]);
end;
