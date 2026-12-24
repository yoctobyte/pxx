{ SPDX-License-Identifier: MPL-2.0 }
{ casm_a64_sys.inc -- the AArch64 inline-asm instructions a freestanding
  kernel needs, beside casm_a64.inc's data processing: system registers
  (mrs/msr by name and as s<op0>_<op1>_c<n>_c<m>_<op2>), PSTATE fields
  (daifset/daifclr/spsel), barriers, TLB/cache/address-translation
  maintenance, exception and hint instructions, .inst, and the memory forms
  of loads, stores, pairs, exclusives, acquire/release and unprivileged
  loads/stores. Every encoding is checked against llvm-mc by
  tools/check_casm_a64_encodings.sh (test/casm_a64_encodings.s).
  feature-aarch64-kernel-mode-codegen (item 1) }

{ op0:op1:CRn:CRm:op2 of a named system register, packed as the MRS/MSR
  bits 20..5 want them (op0 shl 14 or op1 shl 11 or CRn shl 7 or CRm shl 3
  or op2); -1 when the name is not known }
function CA64SysRegNamed(const s: AnsiString): Integer;
  function E(op0, op1, crn, crm, op2: Integer): Integer;
  begin
    E := (op0 shl 14) or (op1 shl 11) or (crn shl 7) or (crm shl 3) or op2;
  end;
begin
  Result := -1;
  if s = 'midr_el1' then Result := E(3,0,0,0,0)
  else if s = 'mpidr_el1' then Result := E(3,0,0,0,5)
  { the debug and performance-monitor controls a kernel's boot sets }
  else if s = 'mdcr_el2' then Result := E(3,4,1,1,1)
  else if s = 'mdcr_el3' then Result := E(3,6,1,3,1)
  else if s = 'pmcr_el0' then Result := E(3,3,9,12,0)
  else if s = 'pmcntenset_el0' then Result := E(3,3,9,12,1)
  else if s = 'pmcntenclr_el0' then Result := E(3,3,9,12,2)
  else if s = 'pmccntr_el0' then Result := E(3,3,9,13,0)
  else if s = 'pmuserenr_el0' then Result := E(3,3,9,14,0)
  else if s = 'pmccfiltr_el0' then Result := E(3,3,14,15,7)
  else if s = 'revidr_el1' then Result := E(3,0,0,0,6)
  else if s = 'id_aa64pfr0_el1' then Result := E(3,0,0,4,0)
  else if s = 'id_aa64pfr1_el1' then Result := E(3,0,0,4,1)
  else if s = 'id_aa64dfr0_el1' then Result := E(3,0,0,5,0)
  else if s = 'id_aa64isar0_el1' then Result := E(3,0,0,6,0)
  else if s = 'id_aa64isar1_el1' then Result := E(3,0,0,6,1)
  else if s = 'id_aa64mmfr0_el1' then Result := E(3,0,0,7,0)
  else if s = 'id_aa64mmfr1_el1' then Result := E(3,0,0,7,1)
  else if s = 'id_aa64mmfr2_el1' then Result := E(3,0,0,7,2)
  else if s = 'sctlr_el1' then Result := E(3,0,1,0,0)
  else if s = 'actlr_el1' then Result := E(3,0,1,0,1)
  else if s = 'cpacr_el1' then Result := E(3,0,1,0,2)
  else if s = 'ttbr0_el1' then Result := E(3,0,2,0,0)
  else if s = 'ttbr1_el1' then Result := E(3,0,2,0,1)
  else if s = 'tcr_el1' then Result := E(3,0,2,0,2)
  else if s = 'spsr_el1' then Result := E(3,0,4,0,0)
  else if s = 'elr_el1' then Result := E(3,0,4,0,1)
  else if s = 'sp_el0' then Result := E(3,0,4,1,0)
  else if s = 'spsel' then Result := E(3,0,4,2,0)
  else if s = 'currentel' then Result := E(3,0,4,2,2)
  else if s = 'icc_pmr_el1' then Result := E(3,0,4,6,0)
  else if s = 'afsr0_el1' then Result := E(3,0,5,1,0)
  else if s = 'afsr1_el1' then Result := E(3,0,5,1,1)
  else if s = 'esr_el1' then Result := E(3,0,5,2,0)
  else if s = 'far_el1' then Result := E(3,0,6,0,0)
  else if s = 'par_el1' then Result := E(3,0,7,4,0)
  else if s = 'mair_el1' then Result := E(3,0,10,2,0)
  else if s = 'amair_el1' then Result := E(3,0,10,3,0)
  else if s = 'vbar_el1' then Result := E(3,0,12,0,0)
  else if s = 'isr_el1' then Result := E(3,0,12,1,0)
  else if s = 'icc_sgi1r_el1' then Result := E(3,0,12,11,5)
  else if s = 'icc_iar1_el1' then Result := E(3,0,12,12,0)
  else if s = 'icc_eoir1_el1' then Result := E(3,0,12,12,1)
  else if s = 'icc_hppir1_el1' then Result := E(3,0,12,12,2)
  else if s = 'icc_bpr1_el1' then Result := E(3,0,12,12,3)
  else if s = 'icc_ctlr_el1' then Result := E(3,0,12,12,4)
  else if s = 'icc_sre_el1' then Result := E(3,0,12,12,5)
  else if s = 'icc_igrpen0_el1' then Result := E(3,0,12,12,6)
  else if s = 'icc_igrpen1_el1' then Result := E(3,0,12,12,7)
  else if s = 'contextidr_el1' then Result := E(3,0,13,0,1)
  else if s = 'tpidr_el1' then Result := E(3,0,13,0,4)
  else if s = 'cntkctl_el1' then Result := E(3,0,14,1,0)
  else if s = 'ccsidr_el1' then Result := E(3,1,0,0,0)
  else if s = 'clidr_el1' then Result := E(3,1,0,0,1)
  else if s = 'csselr_el1' then Result := E(3,2,0,0,0)
  else if s = 'ctr_el0' then Result := E(3,3,0,0,1)
  else if s = 'dczid_el0' then Result := E(3,3,0,0,7)
  else if s = 'nzcv' then Result := E(3,3,4,2,0)
  else if s = 'daif' then Result := E(3,3,4,2,1)
  else if s = 'fpcr' then Result := E(3,3,4,4,0)
  else if s = 'fpsr' then Result := E(3,3,4,4,1)
  else if s = 'tpidr_el0' then Result := E(3,3,13,0,2)
  else if s = 'tpidrro_el0' then Result := E(3,3,13,0,3)
  else if s = 'cntfrq_el0' then Result := E(3,3,14,0,0)
  else if s = 'cntpct_el0' then Result := E(3,3,14,0,1)
  else if s = 'cntvct_el0' then Result := E(3,3,14,0,2)
  else if s = 'cntp_tval_el0' then Result := E(3,3,14,2,0)
  else if s = 'cntp_ctl_el0' then Result := E(3,3,14,2,1)
  else if s = 'cntp_cval_el0' then Result := E(3,3,14,2,2)
  else if s = 'cntv_tval_el0' then Result := E(3,3,14,3,0)
  else if s = 'cntv_ctl_el0' then Result := E(3,3,14,3,1)
  else if s = 'cntv_cval_el0' then Result := E(3,3,14,3,2)
  else if s = 'vpidr_el2' then Result := E(3,4,0,0,0)
  else if s = 'vmpidr_el2' then Result := E(3,4,0,0,5)
  else if s = 'sctlr_el2' then Result := E(3,4,1,0,0)
  else if s = 'hcr_el2' then Result := E(3,4,1,1,0)
  else if s = 'cptr_el2' then Result := E(3,4,1,1,2)
  else if s = 'hstr_el2' then Result := E(3,4,1,1,3)
  else if s = 'ttbr0_el2' then Result := E(3,4,2,0,0)
  else if s = 'tcr_el2' then Result := E(3,4,2,0,2)
  else if s = 'vttbr_el2' then Result := E(3,4,2,1,0)
  else if s = 'vtcr_el2' then Result := E(3,4,2,1,2)
  else if s = 'spsr_el2' then Result := E(3,4,4,0,0)
  else if s = 'elr_el2' then Result := E(3,4,4,0,1)
  else if s = 'sp_el1' then Result := E(3,4,4,1,0)
  else if s = 'esr_el2' then Result := E(3,4,5,2,0)
  else if s = 'far_el2' then Result := E(3,4,6,0,0)
  else if s = 'mair_el2' then Result := E(3,4,10,2,0)
  else if s = 'vbar_el2' then Result := E(3,4,12,0,0)
  else if s = 'icc_sre_el2' then Result := E(3,4,12,9,5)
  else if s = 'tpidr_el2' then Result := E(3,4,13,0,2)
  else if s = 'cntvoff_el2' then Result := E(3,4,14,0,3)
  else if s = 'cnthctl_el2' then Result := E(3,4,14,1,0)
  else if s = 'mdscr_el1' then Result := E(2,0,0,2,2)
  else if s = 'oslar_el1' then Result := E(2,0,1,0,4)
  else if s = 'oslsr_el1' then Result := E(2,0,1,1,4)
  else if s = 'osdlr_el1' then Result := E(2,0,1,3,4);
end;

{ a number of up to 2 decimal digits at s[i..], advancing i; -1 when none }
function CA64SysNum(const s: AnsiString; var i: Integer): Integer;
var n, d: Integer;
begin
  n := 0; d := 0;
  while (i <= Length(s)) and (s[i] >= '0') and (s[i] <= '9') and (d < 2) do
  begin
    n := n * 10 + Ord(s[i]) - Ord('0');
    Inc(i); Inc(d);
  end;
  if d = 0 then n := -1;
  Result := n;
end;

{ the generic spelling s<op0>_<op1>_c<n>_c<m>_<op2> (op0 2 or 3) }
function CA64SysRegOf(const sIn: AnsiString): Integer;
var s: AnsiString; i, op0, op1, crn, crm, op2: Integer;
begin
  s := AsmTextLowerStr(AsmTextTrim(sIn));
  Result := CA64SysRegNamed(s);
  if Result >= 0 then Exit;
  if (Length(s) < 12) or (s[1] <> 's') then Exit;
  i := 2;
  op0 := CA64SysNum(s, i);
  if (i > Length(s)) or (s[i] <> '_') then Exit;
  Inc(i); op1 := CA64SysNum(s, i);
  if (i + 1 > Length(s)) or (s[i] <> '_') or (s[i + 1] <> 'c') then Exit;
  Inc(i, 2); crn := CA64SysNum(s, i);
  if (i + 1 > Length(s)) or (s[i] <> '_') or (s[i + 1] <> 'c') then Exit;
  Inc(i, 2); crm := CA64SysNum(s, i);
  if (i > Length(s)) or (s[i] <> '_') then Exit;
  Inc(i); op2 := CA64SysNum(s, i);
  if i <= Length(s) then Exit;
  if (op0 < 2) or (op0 > 3) or (op1 < 0) or (op1 > 7) or (crn < 0) or (crn > 15) or
     (crm < 0) or (crm > 15) or (op2 < 0) or (op2 > 7) then Exit;
  Result := (op0 shl 14) or (op1 shl 11) or (crn shl 7) or (crm shl 3) or op2;
end;

{ the CRm of a dsb/dmb option; isb takes only sy }
function CA64BarrierOpt(const sIn: AnsiString): Integer;
var s: AnsiString; v: Int64;
begin
  s := AsmTextLowerStr(AsmTextTrim(sIn));
  Result := -1;
  if s = 'sy' then Result := 15 else if s = 'st' then Result := 14
  else if s = 'ld' then Result := 13 else if s = 'ish' then Result := 11
  else if s = 'ishst' then Result := 10 else if s = 'ishld' then Result := 9
  else if s = 'nsh' then Result := 7 else if s = 'nshst' then Result := 6
  else if s = 'nshld' then Result := 5 else if s = 'osh' then Result := 3
  else if s = 'oshst' then Result := 2 else if s = 'oshld' then Result := 1
  else if CA64ImmOf(s, v) and (v >= 0) and (v <= 15) then Result := Integer(v);
end;

{ tlbi / dc / ic / at operation: op1 shl 11 or CRn shl 7 or CRm shl 3 or op2
  (op0 1) and whether it takes a register; -1 when unknown }
function CA64SysOp(const mn, sIn: AnsiString; var takesReg: Boolean): Integer;
var s: AnsiString;
  function E(op1, crn, crm, op2: Integer; reg: Boolean): Integer;
  begin
    takesReg := reg;
    E := (op1 shl 11) or (crn shl 7) or (crm shl 3) or op2;
  end;
begin
  s := AsmTextLowerStr(AsmTextTrim(sIn));
  Result := -1; takesReg := False;
  if mn = 'tlbi' then
  begin
    if s = 'vmalle1is' then Result := E(0,8,3,0,False)
    else if s = 'vmalle1' then Result := E(0,8,7,0,False)
    else if s = 'vae1is' then Result := E(0,8,3,1,True)
    else if s = 'vae1' then Result := E(0,8,7,1,True)
    else if s = 'aside1is' then Result := E(0,8,3,2,True)
    else if s = 'aside1' then Result := E(0,8,7,2,True)
    else if s = 'vaae1is' then Result := E(0,8,3,3,True)
    else if s = 'vaae1' then Result := E(0,8,7,3,True)
    else if s = 'vale1is' then Result := E(0,8,3,5,True)
    else if s = 'vale1' then Result := E(0,8,7,5,True)
    else if s = 'vaale1is' then Result := E(0,8,3,7,True)
    else if s = 'vaale1' then Result := E(0,8,7,7,True)
    else if s = 'alle2' then Result := E(4,8,7,0,False)
    else if s = 'alle2is' then Result := E(4,8,3,0,False)
    else if s = 'vae2' then Result := E(4,8,7,1,True)
    else if s = 'vae2is' then Result := E(4,8,3,1,True)
    else if s = 'alle1' then Result := E(4,8,7,4,False)
    else if s = 'alle1is' then Result := E(4,8,3,4,False)
    else if s = 'vmalls12e1' then Result := E(4,8,7,6,False)
    else if s = 'vmalls12e1is' then Result := E(4,8,3,6,False);
  end
  else if mn = 'dc' then
  begin
    if s = 'ivac' then Result := E(0,7,6,1,True)
    else if s = 'isw' then Result := E(0,7,6,2,True)
    else if s = 'csw' then Result := E(0,7,10,2,True)
    else if s = 'cisw' then Result := E(0,7,14,2,True)
    else if s = 'zva' then Result := E(3,7,4,1,True)
    else if s = 'cvac' then Result := E(3,7,10,1,True)
    else if s = 'cvau' then Result := E(3,7,11,1,True)
    else if s = 'civac' then Result := E(3,7,14,1,True);
  end
  else if mn = 'ic' then
  begin
    if s = 'ialluis' then Result := E(0,7,1,0,False)
    else if s = 'iallu' then Result := E(0,7,5,0,False)
    else if s = 'ivau' then Result := E(3,7,5,1,True);
  end
  else if mn = 'at' then
  begin
    if s = 's1e1r' then Result := E(0,7,8,0,True)
    else if s = 's1e1w' then Result := E(0,7,8,1,True)
    else if s = 's1e0r' then Result := E(0,7,8,2,True)
    else if s = 's1e0w' then Result := E(0,7,8,3,True)
    else if s = 's1e2r' then Result := E(4,7,8,0,True)
    else if s = 's1e2w' then Result := E(4,7,8,1,True);
  end;
end;

{ x0..x30 / w0..w30 / xzr / wzr, or sp/wsp as 31 when allowSp }
function CA64GpOrSp(const sIn: AnsiString; allowSp: Boolean; var r: Integer; var is64: Boolean): Boolean;
var s: AnsiString;
begin
  s := AsmTextLowerStr(AsmTextTrim(sIn));
  if allowSp and (s = 'sp') then begin r := 31; is64 := True; Result := True; Exit; end;
  Result := CA64RegOf(s, r, is64);
end;

{ q0..q31 / d0..d31 / s0..s31 for the pair forms: the size in bytes }
function CA64FpRegOf(const sIn: AnsiString; var r, sz: Integer): Boolean;
var s: AnsiString; i, n: Integer;
begin
  Result := False;
  s := AsmTextLowerStr(AsmTextTrim(sIn));
  if Length(s) < 2 then Exit;
  if s[1] = 'q' then sz := 16 else if s[1] = 'd' then sz := 8
  else if s[1] = 's' then sz := 4 else Exit;
  n := 0;
  for i := 2 to Length(s) do
  begin
    if (s[i] < '0') or (s[i] > '9') then Exit;
    n := n * 10 + Ord(s[i]) - Ord('0');
  end;
  if (Length(s) > 3) or (n > 31) then Exit;
  r := n; Result := True;
end;

{ A memory operand CA64Ops[k] (`[xn]`, `[xn, #imm]`, `[xn, #imm]!`) and an
  optional post-index CA64Ops[k+1] (`#imm`). mode: 0 offset, 1 pre, 2 post. }
procedure CA64MemOp(k: Integer; var rn: Integer; var imm: Int64; var mode: Integer);
var s, inner, a, b: AnsiString; p: Integer; is64: Boolean;
begin
  if k >= CA64N then CA64Fail(CA64Mn + ' needs a memory operand');
  s := AsmTextTrim(CA64Ops[k]);
  mode := 0;
  if (s <> '') and (s[Length(s)] = '!') then
  begin
    mode := 1;
    s := AsmTextTrim(Copy(s, 1, Length(s) - 1));
  end;
  if (Length(s) < 3) or (s[1] <> '[') or (s[Length(s)] <> ']') then
    CA64Fail('operand ' + AIntToStr(k + 1) + ' of ' + CA64Mn + ' is not a memory operand');
  inner := Copy(s, 2, Length(s) - 2);
  p := Pos(',', inner);
  if p = 0 then begin a := inner; b := ''; end
  else begin a := Copy(inner, 1, p - 1); b := Copy(inner, p + 1, Length(inner) - p); end;
  if not CA64GpOrSp(a, True, rn, is64) or not is64 then
    CA64Fail(CA64Mn + ': the base must be an x register or sp');
  imm := 0;
  if AsmTextTrim(b) <> '' then
  begin
    if not CA64ImmOf(b, imm) then CA64Fail(CA64Mn + ': only an immediate offset is supported');
  end
  else if mode = 1 then CA64Fail(CA64Mn + ': a pre-index needs an offset');
  if k + 1 < CA64N then
  begin
    if (mode <> 0) or (AsmTextTrim(b) <> '') then CA64Fail(CA64Mn + ': too many operands');
    if not CA64ImmOf(CA64Ops[k + 1], imm) then CA64Fail(CA64Mn + ': the post-index is not an immediate');
    mode := 2;
    if k + 2 < CA64N then CA64Fail(CA64Mn + ': too many operands');
  end;
end;

{ `[xn, xm]`, `[xn, xm, lsl #s]`, `[xn, wm, uxtw|sxtw {#s}]`, `[xn, xm, sxtx]`:
  the register-offset form (option, S). False for any other operand. }
function CA64MemRegOff(k, size: Integer; var rn, rm, opt, sbit: Integer): Boolean;
var s, inner, a, b, e: AnsiString; p: Integer; is64, m64: Boolean; amt: Int64;
begin
  Result := False;
  if k >= CA64N then Exit;
  s := AsmTextTrim(CA64Ops[k]);
  if (Length(s) < 3) or (s[1] <> '[') or (s[Length(s)] <> ']') then Exit;
  inner := Copy(s, 2, Length(s) - 2);
  p := Pos(',', inner);
  if p = 0 then Exit;
  a := Copy(inner, 1, p - 1); b := AsmTextTrim(Copy(inner, p + 1, Length(inner) - p));
  e := '';
  p := Pos(',', b);
  if p > 0 then begin e := AsmTextLowerStr(AsmTextTrim(Copy(b, p + 1, Length(b) - p))); b := AsmTextTrim(Copy(b, 1, p - 1)); end;
  if not CA64RegOf(b, rm, m64) then Exit;
  if not CA64GpOrSp(a, True, rn, is64) or not is64 then CA64Fail(CA64Mn + ': the base must be an x register or sp');
  if k + 1 < CA64N then CA64Fail(CA64Mn + ': a register offset has no post-index');
  opt := 3; sbit := 0; amt := -1;
  if e <> '' then
  begin
    p := Pos(' ', e);
    if p > 0 then
    begin
      if not CA64ImmOf(AsmTextTrim(Copy(e, p + 1, Length(e) - p)), amt) then CA64Fail(CA64Mn + ': the shift is not a number');
      e := Copy(e, 1, p - 1);
    end;
    if e = 'lsl' then opt := 3 else if e = 'uxtw' then opt := 2
    else if e = 'sxtw' then opt := 6 else if e = 'sxtx' then opt := 7
    else CA64Fail(CA64Mn + ': ' + e + ' is not lsl, uxtw, sxtw or sxtx');
    if (e = 'lsl') and (amt < 0) then CA64Fail(CA64Mn + ': lsl needs an amount');
  end;
  if ((opt = 2) or (opt = 6)) = m64 then CA64Fail(CA64Mn + ': the offset register is the wrong width for its extend');
  if amt > 0 then
  begin
    if amt <> size then CA64Fail(CA64Mn + ': the shift must be the access size');
    sbit := 1;
  end
  else if amt = 0 then sbit := 0;
  Result := True;
end;

{ ldr/str and their b/h forms, ldur/stur, ldtr/sttr (+b/h). size 0..3. }
procedure CA64LdSt(isLoad: Boolean; size: Integer; unpriv, unscaled: Boolean);
var rt, rn, mode, rm, opt, sbit: Integer; imm: Int64; is64: Boolean; base: Int64;
begin
  if not CA64GpOrSp(CA64Ops[0], False, rt, is64) then
    CA64Fail('operand 1 of ' + CA64Mn + ' is not a register');
  if size < 0 then begin if is64 then size := 3 else size := 2; end
  else if is64 then CA64Fail(CA64Mn + ' takes a w register');
  if not unpriv and not unscaled and CA64MemRegOff(1, size, rn, rm, opt, sbit) then
  begin
    if isLoad then base := $38600800 else base := $38200800;
    CA64Word(base or (Int64(size) shl 30) or (Int64(rm) shl 16) or (Int64(opt) shl 13) or
             (Int64(sbit) shl 12) or (Int64(rn) shl 5) or rt);
    Exit;
  end;
  CA64MemOp(1, rn, imm, mode);
  if isLoad then base := $38400000 else base := $38000000;
  base := base or (Int64(size) shl 30);
  if unpriv or unscaled then
  begin
    if mode <> 0 then CA64Fail(CA64Mn + ' has no pre- or post-index form');
    if (imm < -256) or (imm > 255) then CA64Fail(CA64Mn + ': offset out of range');
    if unpriv then base := base or $800;
    CA64Word(base or ((imm and $1FF) shl 12) or (Int64(rn) shl 5) or rt);
    Exit;
  end;
  if mode <> 0 then
  begin
    if (imm < -256) or (imm > 255) then CA64Fail(CA64Mn + ': offset out of range');
    if mode = 1 then base := base or $C00 else base := base or $400;
    CA64Word(base or ((imm and $1FF) shl 12) or (Int64(rn) shl 5) or rt);
    Exit;
  end;
  if (imm >= 0) and ((imm and ((1 shl size) - 1)) = 0) and ((imm shr size) <= 4095) then
    CA64Word(base or $01000000 or ((imm shr size) shl 10) or (Int64(rn) shl 5) or rt)
  else if (imm >= -256) and (imm <= 255) then
    CA64Word(base or ((imm and $1FF) shl 12) or (Int64(rn) shl 5) or rt)   { as ldur/stur }
  else CA64Fail(CA64Mn + ': offset out of range');
end;

{ ldp/stp of x, w, q, d or s registers }
procedure CA64Pair(isLoad: Boolean);
var r1, r2, rn, mode, sz, sz2, scale: Integer; imm: Int64; is64, b2: Boolean; base: Int64;
begin
  if CA64N < 3 then CA64Fail(CA64Mn + ' takes 3 operands');
  if CA64GpOrSp(CA64Ops[0], False, r1, is64) then
  begin
    if not CA64GpOrSp(CA64Ops[1], False, r2, b2) or (b2 <> is64) then
      CA64Fail(CA64Mn + ': the two registers differ in width');
    if is64 then begin base := $A8000000; scale := 3; end
    else begin base := $28000000; scale := 2; end;
  end
  else if CA64FpRegOf(CA64Ops[0], r1, sz) then
  begin
    if not CA64FpRegOf(CA64Ops[1], r2, sz2) or (sz2 <> sz) then
      CA64Fail(CA64Mn + ': the two registers differ in width');
    if sz = 16 then begin base := $AC000000; scale := 4; end
    else if sz = 8 then begin base := $6C000000; scale := 3; end
    else begin base := $2C000000; scale := 2; end;
  end
  else CA64Fail('operand 1 of ' + CA64Mn + ' is not a register');
  CA64MemOp(2, rn, imm, mode);
  if (imm and ((1 shl scale) - 1)) <> 0 then CA64Fail(CA64Mn + ': the offset is not a multiple of the size');
  imm := imm div (1 shl scale);
  if (imm < -64) or (imm > 63) then CA64Fail(CA64Mn + ': offset out of range');
  if mode = 0 then base := base or $01000000
  else if mode = 1 then base := base or $01800000
  else base := base or $00800000;
  if isLoad then base := base or $00400000;
  CA64Word(base or ((imm and $7F) shl 15) or (Int64(r2) shl 10) or (Int64(rn) shl 5) or r1);
end;

{ ldxr/ldaxr/stxr/stlxr/ldar/stlr and their b/h forms. op is the word for
  size 0 with Rs = 31 where the form has none. }
procedure CA64Excl(op: Int64; size: Integer; hasStatus: Boolean);
var rs, rt, rn, mode, k: Integer; imm: Int64; is64, b: Boolean;
begin
  k := 0; rs := 31;
  if hasStatus then
  begin
    if not CA64GpOrSp(CA64Ops[0], False, rs, b) or b then
      CA64Fail(CA64Mn + ': the status register must be a w register');
    k := 1;
    op := op and not (Int64(31) shl 16);
  end;
  if (k >= CA64N) or not CA64GpOrSp(CA64Ops[k], False, rt, is64) then
    CA64Fail('operand ' + AIntToStr(k + 1) + ' of ' + CA64Mn + ' is not a register');
  if size < 0 then begin if is64 then size := 3 else size := 2; end
  else if is64 then CA64Fail(CA64Mn + ' takes a w register');
  CA64MemOp(k + 1, rn, imm, mode);
  if (mode <> 0) or (imm <> 0) then CA64Fail(CA64Mn + ' takes only [xn]');
  CA64Word(op or (Int64(size) shl 30) or (Int64(rs) shl 16) or (Int64(rn) shl 5) or rt);
end;

{ The ARMv8.1 LSE atomics: cas / swp / ld<op> / st<op>, each with the
  orders '' a l al and the b/h sizes (size here; -1 = from the register).
  ld<op>: add clr eor set smax smin umax umin (opc 0..7); st<op> is ld<op>
  with Rt = the zero register and takes Rs, [Xn]. Encodings checked against
  llvm-mc -mattr=+lse (test/casm_a64_encodings.s). Answers False for a name
  outside the family. feature-aarch64-kernel-mode-codegen }
function CA64Lse(const base: AnsiString; size: Integer): Boolean;
const ops: array[0..7] of AnsiString = ('add', 'clr', 'eor', 'set', 'smax', 'smin', 'umax', 'umin');
var fam, ord_: AnsiString; acq, rel, st, is64, is64b: Boolean;
    opc, rs, rt, rn, mode, k, memAt: Integer; imm, w: Int64;
begin
  Result := False;
  fam := base; ord_ := '';
  if (Length(fam) > 2) and (Copy(fam, Length(fam) - 1, 2) = 'al') then begin ord_ := 'al'; fam := Copy(fam, 1, Length(fam) - 2); end
  else if (Length(fam) > 1) and ((fam[Length(fam)] = 'a') or (fam[Length(fam)] = 'l')) then
  begin ord_ := fam[Length(fam)]; fam := Copy(fam, 1, Length(fam) - 1); end;
  acq := (ord_ = 'a') or (ord_ = 'al');
  rel := (ord_ = 'l') or (ord_ = 'al');
  st := False; opc := -1;
  if fam = 'cas' then opc := 100
  else if fam = 'swp' then opc := 101
  else
    for k := 0 to 7 do
      if fam = 'ld' + ops[k] then opc := k
      else if fam = 'st' + ops[k] then begin opc := k; st := True; end;
  if opc < 0 then Exit;
  { st<op> has no acquire form (its result is discarded) }
  if st and acq then Exit;
  if st then
  begin
    if CA64N <> 2 then CA64Fail(CA64Mn + ' takes Rs, [Xn]');
    if not CA64GpOrSp(CA64Ops[0], False, rs, is64) then CA64Fail(CA64Mn + ': operand 1 is not a register');
    rt := 31; memAt := 1;
  end
  else
  begin
    if CA64N <> 3 then CA64Fail(CA64Mn + ' takes Rs, Rt, [Xn]');
    if not CA64GpOrSp(CA64Ops[0], False, rs, is64) then CA64Fail(CA64Mn + ': operand 1 is not a register');
    if not CA64GpOrSp(CA64Ops[1], False, rt, is64b) or (is64b <> is64) then
      CA64Fail(CA64Mn + ': the two registers must be the same width');
    memAt := 2;
  end;
  if size < 0 then begin if is64 then size := 3 else size := 2; end
  else if is64 then CA64Fail(CA64Mn + ' takes w registers');
  CA64MemOp(memAt, rn, imm, mode);
  if (mode <> 0) or (imm <> 0) then CA64Fail(CA64Mn + ' takes only [xn]');
  if opc = 100 then
  begin
    w := $08A07C00;
    if acq then w := w or $00400000;
    if rel then w := w or $00008000;
  end
  else
  begin
    w := $38200000;
    if opc = 101 then w := w or $00008000 else w := w or (Int64(opc) shl 12);
    if acq then w := w or $00800000;
    if rel then w := w or $00400000;
  end;
  CA64Word(w or (Int64(size) shl 30) or (Int64(rs) shl 16) or (Int64(rn) shl 5) or rt);
  Result := True;
end;

{ ---- labels and branches inside ONE asm block --------------------------
  Both ends are in the block's own bytes, so a branch is resolved when the
  block is done (CA64ResolveLabels): no relocation. `name:` and GNU's numeric
  `1:` with `1b` (the nearest before) / `1f` (the nearest after). A label the
  block does not define is refused. }
const
  CA64_MAX_LBL = 128;
var
  CA64LblName: array[0..CA64_MAX_LBL-1] of AnsiString;
  CA64LblPos: array[0..CA64_MAX_LBL-1] of Integer;
  CA64LblCount: Integer;
  CA64FixName: array[0..CA64_MAX_LBL-1] of AnsiString;
  CA64FixPos: array[0..CA64_MAX_LBL-1] of Integer;
  CA64FixKind: array[0..CA64_MAX_LBL-1] of Integer;   { 26: b, 19: b.cond/cbz, 14: tbz }
  CA64FixCount: Integer;

procedure CA64DefLabel(const nm: AnsiString);
begin
  if CA64LblCount >= CA64_MAX_LBL then CA64Fail('too many labels in one asm block');
  CA64LblName[CA64LblCount] := nm;
  CA64LblPos[CA64LblCount] := AsmBytesCount;
  Inc(CA64LblCount);
end;

{ the branch word at the current position, to be patched with the label's
  distance }
procedure CA64BranchTo(word: Int64; const target: AnsiString; kind: Integer);
var t: AnsiString;
begin
  t := AsmTextTrim(target);
  if (t = '') or (t[1] = '#') then CA64Fail(CA64Mn + ' needs a label');
  if CA64FixCount >= CA64_MAX_LBL then CA64Fail('too many branches in one asm block');
  CA64FixName[CA64FixCount] := t;
  CA64FixPos[CA64FixCount] := AsmBytesCount;
  CA64FixKind[CA64FixCount] := kind;
  Inc(CA64FixCount);
  CA64Word(word);
end;

procedure CA64ResolveLabels;
var f, i, at, k, digits: Integer; nm: AnsiString; dir: Char; d, w, mask: Int64;
begin
  for f := 0 to CA64FixCount - 1 do
  begin
    nm := CA64FixName[f];
    at := -1;
    dir := ' ';
    digits := 0;
    for k := 1 to Length(nm) do if (nm[k] >= '0') and (nm[k] <= '9') then Inc(digits);
    if (Length(nm) >= 2) and (digits = Length(nm) - 1) and
       ((nm[Length(nm)] = 'b') or (nm[Length(nm)] = 'f')) then
    begin
      dir := nm[Length(nm)];
      nm := Copy(nm, 1, Length(nm) - 1);
    end;
    if dir = 'b' then
    begin
      for i := 0 to CA64LblCount - 1 do
        if (CA64LblName[i] = nm) and (CA64LblPos[i] <= CA64FixPos[f]) then at := CA64LblPos[i];
    end
    else if dir = 'f' then
    begin
      for i := CA64LblCount - 1 downto 0 do
        if (CA64LblName[i] = nm) and (CA64LblPos[i] > CA64FixPos[f]) then at := CA64LblPos[i];
    end
    else
      for i := 0 to CA64LblCount - 1 do
        if CA64LblName[i] = nm then
        begin
          if at >= 0 then Error('C: aarch64 inline asm: label ' + nm + ' is defined twice');
          at := CA64LblPos[i];
        end;
    if at < 0 then
      Error('C: aarch64 inline asm: branch to ' + CA64FixName[f] +
            ', which this asm block does not define (a branch out of the block is not supported)');
    d := (at - CA64FixPos[f]) div 4;
    k := CA64FixKind[f];
    mask := (Int64(1) shl k) - 1;
    if (d < -(Int64(1) shl (k - 1))) or (d >= (Int64(1) shl (k - 1))) then
      Error('C: aarch64 inline asm: branch to ' + CA64FixName[f] + ' is out of range');
    w := 0;
    for i := 0 to 3 do w := w or (Int64(AsmBytes[CA64FixPos[f] + i]) shl (8 * i));
    if k = 26 then w := w or (d and mask)
    else if k = 19 then w := w or ((d and mask) shl 5)
    else w := w or ((d and mask) shl 5);
    for i := 0 to 3 do AsmBytes[CA64FixPos[f] + i] := Byte((w shr (8 * i)) and $FF);
  end;
end;

{ b, b.cond / b<cond>, cbz/cbnz, tbz/tbnz to a label of this block }
function CA64EncodeBranch(const mn: AnsiString): Boolean;
var cc, rt: Integer; is64: Boolean; v: Int64;
begin
  Result := True;
  if mn = 'b' then begin CA64Need(1); CA64BranchTo($14000000, CA64Ops[0], 26); Exit; end;
  cc := -1;
  if (Length(mn) > 2) and (mn[1] = 'b') and (mn[2] = '.') then cc := CA64Cond(Copy(mn, 3, Length(mn) - 2))
  else if (Length(mn) = 3) and (mn[1] = 'b') then cc := CA64Cond(Copy(mn, 2, 2));
  if (cc >= 0) and (cc <= 14) then
  begin
    CA64Need(1); CA64BranchTo($54000000 or cc, CA64Ops[0], 19); Exit;
  end;
  if (mn = 'cbz') or (mn = 'cbnz') then
  begin
    CA64Need(2);
    if not CA64GpOrSp(CA64Ops[0], False, rt, is64) then CA64Fail(mn + ' takes a register');
    if mn = 'cbz' then v := $34000000 else v := $35000000;
    if is64 then v := v or $80000000;
    CA64BranchTo(v or rt, CA64Ops[1], 19);
    Exit;
  end;
  if (mn = 'tbz') or (mn = 'tbnz') then
  begin
    CA64Need(3);
    if not CA64GpOrSp(CA64Ops[0], False, rt, is64) then CA64Fail(mn + ' takes a register');
    v := CA64I(1);
    if (v < 0) or (v > 63) or ((v > 31) and not is64) then CA64Fail(mn + ': bit number out of range');
    if mn = 'tbz' then cc := 0 else cc := 1;
    CA64BranchTo($36000000 or (Int64(cc) shl 24) or ((v shr 5) shl 31) or ((v and 31) shl 19) or rt,
                 CA64Ops[2], 14);
    Exit;
  end;
  Result := False;
end;

{ True when mn is one of these instructions (then it is encoded) }
function CA64EncodeSys(const mn: AnsiString): Boolean;
var r, rt: Integer; so: Int64; b64, takesReg: Boolean; v: Int64; sfx: Char; base: AnsiString;
begin
  Result := True;
  if CA64EncodeBranch(mn) then Exit;
  if (mn = 'mrs') or (mn = 'msr') then
  begin
    CA64Need(2);
    if mn = 'msr' then
    begin
      { PSTATE fields take an immediate }
      base := AsmTextLowerStr(AsmTextTrim(CA64Ops[0]));
      if (base = 'daifset') or (base = 'daifclr') or ((base = 'spsel') and not CA64IsReg(1)) then
      begin
        v := CA64I(1);
        if (v < 0) or (v > 15) then CA64Fail('msr: the immediate is out of range');
        if base = 'daifset' then so := $D500401F or (3 shl 16) or (6 shl 5)
        else if base = 'daifclr' then so := $D500401F or (3 shl 16) or (7 shl 5)
        else so := $D500401F or (0 shl 16) or (5 shl 5);
        CA64Word(so or (v shl 8));
        Exit;
      end;
      so := CA64SysRegOf(CA64Ops[0]);
      if so < 0 then CA64Fail('msr: ' + CA64Ops[0] + ' is not a known system register');
      if not CA64GpOrSp(CA64Ops[1], False, rt, b64) or not b64 then CA64Fail('msr takes an x register');
      CA64Word($D5000000 or (Int64(so) shl 5) or rt);
    end
    else
    begin
      if not CA64GpOrSp(CA64Ops[0], False, rt, b64) or not b64 then CA64Fail('mrs takes an x register');
      so := CA64SysRegOf(CA64Ops[1]);
      if so < 0 then CA64Fail('mrs: ' + CA64Ops[1] + ' is not a known system register');
      CA64Word($D5200000 or (Int64(so) shl 5) or rt);
    end;
    Exit;
  end;
  if (mn = 'dsb') or (mn = 'dmb') or (mn = 'isb') then
  begin
    if (mn = 'isb') and (CA64N = 0) then so := 15
    else
    begin
      CA64Need(1);
      so := CA64BarrierOpt(CA64Ops[0]);
      if so < 0 then CA64Fail(mn + ': ' + CA64Ops[0] + ' is not a barrier option');
    end;
    if mn = 'dsb' then CA64Word($D503309F or (Int64(so) shl 8))
    else if mn = 'dmb' then CA64Word($D50330BF or (Int64(so) shl 8))
    else CA64Word($D50330DF or (Int64(so) shl 8));
    Exit;
  end;
  if (mn = 'tlbi') or (mn = 'dc') or (mn = 'ic') or (mn = 'at') then
  begin
    if CA64N < 1 then CA64Fail(mn + ' needs an operation');
    so := CA64SysOp(mn, CA64Ops[0], takesReg);
    if so < 0 then CA64Fail(mn + ': ' + CA64Ops[0] + ' is not a known operation');
    rt := 31;
    if takesReg then
    begin
      CA64Need(2);
      if not CA64GpOrSp(CA64Ops[1], False, rt, b64) or not b64 then CA64Fail(mn + ' takes an x register');
    end
    else CA64Need(1);
    CA64Word($D5080000 or (Int64(so) shl 5) or rt);
    Exit;
  end;
  if mn = 'eret' then begin CA64Need(0); CA64Word($D69F03E0); Exit; end;
  if mn = 'wfi' then begin CA64Need(0); CA64Word($D503207F); Exit; end;
  if mn = 'wfe' then begin CA64Need(0); CA64Word($D503205F); Exit; end;
  if mn = 'sev' then begin CA64Need(0); CA64Word($D503209F); Exit; end;
  if mn = 'sevl' then begin CA64Need(0); CA64Word($D50320BF); Exit; end;
  if mn = 'yield' then begin CA64Need(0); CA64Word($D503203F); Exit; end;
  if (mn = 'svc') or (mn = 'hvc') or (mn = 'smc') or (mn = 'brk') or (mn = 'hlt') then
  begin
    CA64Need(1); v := CA64I(0);
    if (v < 0) or (v > $FFFF) then CA64Fail(mn + ': the immediate is out of range');
    if mn = 'svc' then so := $D4000001 else if mn = 'hvc' then so := $D4000002
    else if mn = 'smc' then so := $D4000003 else if mn = 'brk' then so := $D4200000
    else so := $D4400000;
    CA64Word(so or (v shl 5));
    Exit;
  end;
  if mn = '.inst' then
  begin
    if CA64N < 1 then CA64Fail('.inst needs a value');
    for r := 0 to CA64N - 1 do
    begin
      v := CA64I(r);
      if (v < 0) or (v > $FFFFFFFF) then CA64Fail('.inst: the value is not a 32-bit word');
      CA64Word(v);
    end;
    Exit;
  end;
  { memory forms }
  if (mn = 'ldp') or (mn = 'stp') then begin CA64Pair(mn = 'ldp'); Exit; end;
  sfx := ' ';
  base := mn;
  if (Length(mn) > 3) and ((mn[Length(mn)] = 'b') or (mn[Length(mn)] = 'h')) and
     (mn <> 'ldtrh') and (mn <> 'sttrh') and (mn <> 'ldtrb') and (mn <> 'sttrb') then
  begin
    sfx := mn[Length(mn)];
    base := Copy(mn, 1, Length(mn) - 1);
  end;
  if (mn = 'ldtrb') or (mn = 'sttrb') or (mn = 'ldtrh') or (mn = 'sttrh') then
  begin
    sfx := mn[Length(mn)];
    base := Copy(mn, 1, Length(mn) - 1);
  end;
  if sfx = 'b' then r := 0 else if sfx = 'h' then r := 1 else r := -1;
  if CA64N < 2 then begin Result := False; Exit; end;
  if (base = 'ldr') or (base = 'str') then begin CA64LdSt(base = 'ldr', r, False, False); Exit; end;
  if (base = 'ldur') or (base = 'stur') then begin CA64LdSt(base = 'ldur', r, False, True); Exit; end;
  if (base = 'ldtr') or (base = 'sttr') then begin CA64LdSt(base = 'ldtr', r, True, False); Exit; end;
  if base = 'ldxr' then begin CA64Excl($085F7C00, r, False); Exit; end;
  if base = 'ldaxr' then begin CA64Excl($085FFC00, r, False); Exit; end;
  if base = 'ldar' then begin CA64Excl($08DFFC00, r, False); Exit; end;
  if base = 'stlr' then begin CA64Excl($089FFC00, r, False); Exit; end;
  if base = 'stxr' then begin CA64Excl($08007C00, r, True); Exit; end;
  if base = 'stlxr' then begin CA64Excl($0800FC00, r, True); Exit; end;
  if CA64Lse(base, r) then Exit;
  Result := False;
end;
