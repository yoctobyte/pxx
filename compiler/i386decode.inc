{ i386 instruction decoding over Code[], shared by the backend (the
  register-local check, IREmitMachineCode386), DCE's live-body shrinker and
  the -m16 re-encoder (dce.inc). Before the i386 backend in the include
  order: FPC wants a routine declared before its first use. }

const
  I386SB_CS = $C8;   { register bits 3 (ebx), 6 (esi), 7 (edi) }

var
  I386SbLastMr : Integer;   { where the last I386SbModRM read its ModRM: the caller sets -1 before I386SbInsn }

function I386SbB(p, lim: Integer): Integer;
begin
  if (p < 0) or (p >= lim) then Result := -1 else Result := Code[p];
end;

procedure I386SbReg(r: Integer; byteReg: Boolean; var m: Integer);
{ an 8-bit register number 4..7 is ah..bh: set both readings }
begin
  m := m or (1 shl r);
  if byteReg then m := m or (1 shl (r and 3));
end;

function I386SbModRM(p, lim: Integer; regIsGpr, byteOp: Boolean; var m: Integer): Integer;
{ The length of the ModRM, SIB and displacement at p, the registers they
  name added to m; -1 past lim. regIsGpr False: the reg field is an opcode
  extension, a segment, control or debug register. }
var b, md, rg, rm, sib, n: Integer;
begin
  Result := -1;
  I386SbLastMr := p;
  b := I386SbB(p, lim);
  if b < 0 then Exit;
  md := b shr 6;
  rg := (b shr 3) and 7;
  rm := b and 7;
  if regIsGpr then I386SbReg(rg, byteOp, m);
  if md = 3 then
  begin
    I386SbReg(rm, byteOp, m);
    Result := 1;
    Exit;
  end;
  n := 1;
  if rm = 4 then
  begin
    sib := I386SbB(p + 1, lim);
    if sib < 0 then Exit;
    n := 2;
    if ((sib shr 3) and 7) <> 4 then I386SbReg((sib shr 3) and 7, False, m);
    if ((sib and 7) = 5) and (md = 0) then
      n := n + 4
    else
      I386SbReg(sib and 7, False, m);
  end
  else if (rm = 5) and (md = 0) then
    n := n + 4
  else
    I386SbReg(rm, False, m);
  if md = 1 then n := n + 1
  else if md = 2 then n := n + 4;
  if p + n > lim then Exit;
  Result := n;
end;

function I386SbModImm(p, lim: Integer; regIsGpr, byteOp: Boolean; imm: Integer; var m: Integer): Integer;
begin
  Result := I386SbModRM(p, lim, regIsGpr, byteOp, m);
  if Result >= 0 then Result := Result + imm;
end;

function I386SbInsn(p, lim: Integer; var len, m, jpos, jsize: Integer): Boolean;
{ One instruction at p: its length, the registers it names in m (a bit per
  register number; an implicit user sets what it uses), and a relative
  branch's displacement position and size (jpos -1: none). False: not
  understood, and the caller leaves the body as it is. }
var q, b, b2, bb, n, opsz, rg: Integer;
begin
  Result := False;
  len := 0; jpos := -1; jsize := 0;
  q := p;
  opsz := 4;
  b := I386SbB(q, lim);
  while (b = $66) or (b = $F2) or (b = $F3) or (b = $F0) or (b = $2E) or
        (b = $36) or (b = $3E) or (b = $26) or (b = $64) or (b = $65) do
  begin
    if b = $66 then opsz := 2;
    Inc(q);
    b := I386SbB(q, lim);
  end;
  if b < 0 then Exit;
  Inc(q);
  n := -1;
  if b = $0F then
  begin
    b2 := I386SbB(q, lim);
    if b2 < 0 then Exit;
    Inc(q);
    if (b2 >= $80) and (b2 <= $8F) then
      begin jpos := q; jsize := 4; n := 4; end
    else if (b2 >= $90) and (b2 <= $9F) then n := I386SbModRM(q, lim, False, True, m)
    else if (b2 >= $40) and (b2 <= $4F) then n := I386SbModRM(q, lim, True, False, m)
    else if (b2 >= $C8) and (b2 <= $CF) then
      begin I386SbReg(b2 and 7, False, m); n := 0; end
    else if b2 = $A2 then
      begin m := m or $0F; n := 0; end                         { cpuid writes ebx }
    else if b2 = $C7 then
      begin m := m or I386SB_CS; n := I386SbModRM(q, lim, False, False, m); end   { cmpxchg8b: ecx:ebx }
    else if (b2 = $1E) and (I386SbB(q, lim) = $FB) then n := 1    { endbr32 }
    else if (b2 = $1F) or (b2 = $18) or (b2 = $0D) or (b2 = $00) or (b2 = $01) or (b2 = $AE) or
            ((b2 >= $20) and (b2 <= $23)) then
      n := I386SbModRM(q, lim, False, False, m)
    else if (b2 = $BA) or ((b2 >= $71) and (b2 <= $73)) then
      n := I386SbModImm(q, lim, False, False, 1, m)
    else if (b2 = $A4) or (b2 = $AC) or (b2 = $70) or (b2 = $C2) or (b2 = $C4) or
            (b2 = $C5) or (b2 = $C6) then
      n := I386SbModImm(q, lim, True, False, 1, m)
    else if (b2 = $B0) or (b2 = $C0) or (b2 = $B6) or (b2 = $BE) then
      n := I386SbModRM(q, lim, True, True, m)
    else if (b2 = $A3) or (b2 = $A5) or (b2 = $AB) or (b2 = $AD) or (b2 = $AF) or
            ((b2 >= $B1) and (b2 <= $B5)) or (b2 = $B7) or ((b2 >= $BB) and (b2 <= $BD)) or
            (b2 = $BF) or (b2 = $C1) then
      n := I386SbModRM(q, lim, True, False, m)
    else if (b2 = $A0) or (b2 = $A1) or (b2 = $A8) or (b2 = $A9) or (b2 = $0B) or
            ((b2 >= $30) and (b2 <= $32)) or (b2 = $06) or (b2 = $08) or (b2 = $09) or (b2 = $77) then
      n := 0
    else if ((b2 >= $10) and (b2 <= $17)) or ((b2 >= $28) and (b2 <= $2F)) or
            ((b2 >= $50) and (b2 <= $6F)) or ((b2 >= $74) and (b2 <= $76)) or
            ((b2 >= $7C) and (b2 <= $7F)) or ((b2 >= $D0) and (b2 <= $FE)) then
      n := I386SbModRM(q, lim, True, False, m);
  end
  else if b < $40 then
  begin
    if (b and 7) <= 3 then n := I386SbModRM(q, lim, True, (b and 1) = 0, m)
    else if (b and 7) = 4 then n := 1
    else if (b and 7) = 5 then n := opsz
    else n := 0;          { push/pop of a segment, daa/das/aaa/aas }
  end
  else if b <= $5F then
    begin I386SbReg(b and 7, False, m); n := 0; end
  else if (b = $60) or (b = $61) then
    begin m := m or $FF; n := 0; end
  else if b = $68 then n := opsz
  else if b = $6A then n := 1
  else if b = $69 then n := I386SbModImm(q, lim, True, False, opsz, m)
  else if b = $6B then n := I386SbModImm(q, lim, True, False, 1, m)
  else if (b >= $6C) and (b <= $6F) then
    begin m := m or $C4; n := 0; end                           { ins/outs: esi edi dx }
  else if (b >= $70) and (b <= $7F) then
    begin jpos := q; jsize := 1; n := 1; end
  else if (b = $80) or (b = $83) then n := I386SbModImm(q, lim, False, b = $80, 1, m)
  else if b = $81 then n := I386SbModImm(q, lim, False, False, opsz, m)
  else if (b >= $84) and (b <= $8B) then n := I386SbModRM(q, lim, True, (b and 1) = 0, m)
  else if (b = $8C) or (b = $8E) or (b = $8F) then n := I386SbModRM(q, lim, False, False, m)
  else if b = $8D then n := I386SbModRM(q, lim, True, False, m)
  else if (b >= $90) and (b <= $97) then
    begin I386SbReg(b and 7, False, m); m := m or 1; n := 0; end
  else if (b >= $98) and (b <= $9F) and (b <> $9A) then n := 0
  else if (b >= $A0) and (b <= $A3) then n := 4
  else if ((b >= $A4) and (b <= $A7)) or ((b >= $AA) and (b <= $AF)) then
    begin m := m or $C0; n := 0; end                           { string ops: esi edi }
  else if b = $A8 then n := 1
  else if b = $A9 then n := opsz
  else if (b >= $B0) and (b <= $B7) then
    begin I386SbReg(b and 7, True, m); n := 1; end
  else if (b >= $B8) and (b <= $BF) then
    begin I386SbReg(b and 7, False, m); n := opsz; end
  else if (b = $C0) or (b = $C1) or (b = $C6) then
    n := I386SbModImm(q, lim, False, (b = $C0) or (b = $C6), 1, m)
  else if b = $C7 then n := I386SbModImm(q, lim, False, False, opsz, m)
  else if (b = $C2) or (b = $CA) then n := 2
  else if (b = $C3) or (b = $C9) or (b = $CB) or (b = $CC) then n := 0
  else if b = $C8 then n := 3
  else if b = $CD then
    begin m := m or $FF; n := 1; end                           { int: a BIOS or kernel call may use anything }
  else if (b >= $D0) and (b <= $D3) then n := I386SbModRM(q, lim, False, (b = $D0) or (b = $D2), m)
  else if (b = $D4) or (b = $D5) then n := 1
  else if b = $D7 then
    begin m := m or $09; n := 0; end                           { xlat: ebx }
  else if (b >= $D8) and (b <= $DF) then n := I386SbModRM(q, lim, False, False, m)
  else if (b >= $E0) and (b <= $E3) then
    begin jpos := q; jsize := 1; n := 1; end
  else if (b >= $E4) and (b <= $E7) then n := 1
  else if (b = $E8) or (b = $E9) then
    begin jpos := q; jsize := 4; n := 4; end
  else if b = $EB then
    begin jpos := q; jsize := 1; n := 1; end
  else if (b >= $EC) and (b <= $EF) then n := 0
  else if (b = $F4) or (b = $F5) or ((b >= $F8) and (b <= $FD)) then n := 0
  else if (b = $F6) or (b = $F7) then
  begin
    bb := I386SbB(q, lim);
    if bb < 0 then Exit;
    rg := (bb shr 3) and 7;
    n := I386SbModRM(q, lim, False, b = $F6, m);
    if (n >= 0) and (rg <= 1) then
    begin
      if b = $F6 then n := n + 1 else n := n + opsz;
    end;
  end
  else if b = $FE then n := I386SbModRM(q, lim, False, True, m)
  else if b = $FF then
  begin
    bb := I386SbB(q, lim);
    if bb < 0 then Exit;
    rg := (bb shr 3) and 7;
    if rg <= 2 then n := I386SbModRM(q, lim, False, False, m)
    else if rg = 6 then n := I386SbModRM(q, lim, False, False, m);
    { 3 and 5 are far, 4 is an indirect jump, 7 is undefined: not understood }
  end;
  if n < 0 then Exit;
  len := (q - p) + n;
  if p + len > lim then Exit;
  Result := True;
end;

function I386SbRead32(p: Integer): Integer;
{ a signed little-endian dword of Code }
var v: Int64;
begin
  v := Int64(Code[p]) or (Int64(Code[p + 1]) shl 8) or (Int64(Code[p + 2]) shl 16) or (Int64(Code[p + 3]) shl 24);
  if v >= $80000000 then v := v - $100000000;
  Result := Integer(v);
end;

function M16ByteOp1(b: Integer): Boolean;
{ a one-byte opcode whose operand is a byte (or that has no operand size) }
begin
  if b < $40 then
  begin
    Result := ((b and 7) = 0) or ((b and 7) = 2) or ((b and 7) = 4) or
              (b = $27) or (b = $2F) or (b = $37) or (b = $3F);
    Exit;
  end;
  case b of
    $6C, $6E, $70..$7F, $80, $82, $84, $86, $88, $8A, $8E, $90, $9B, $9E, $9F,
    $A0, $A2, $A4, $A6, $A8, $AA, $AC, $AE, $B0..$B7, $C0, $C6, $CC, $CD, $CE,
    $D0, $D2, $D4, $D5, $D7, $D8..$DF, $E0..$E4, $E6, $EB, $EC, $EE, $F4, $F5,
    $F6, $F8..$FE:
      Result := True;
  else
    Result := False;
  end;
end;

function M16ModRM1(b: Integer): Boolean;
begin
  if b < $40 then begin Result := (b and 7) < 4; Exit; end;
  case b of
    $62, $63, $69, $6B, $80..$8F, $C0, $C1, $C4..$C7, $D0..$D3, $D8..$DF, $F6, $F7, $FE, $FF:
      Result := True;
  else
    Result := False;
  end;
end;

function M16ModRM0F(b2: Integer): Boolean;
begin
  case b2 of
    $05..$0B, $30..$37, $77, $80..$8F, $A0..$A2, $A8..$AA, $C8..$CF:
      Result := False;
  else
    Result := True;
  end;
end;

function M16Sse0F(b2: Integer): Boolean;
{ SSE/MMX two-byte opcodes, where 66 is not an operand size: refused }
begin
  case b2 of
    $10..$17, $28..$2F, $38, $3A, $50..$7F, $C2, $C4..$C6, $D0..$FF:
      Result := True;
  else
    Result := False;
  end;
end;

