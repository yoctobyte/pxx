{ ir_codegen_x80.inc -- C `long double` arithmetic at 80 bits on x86-64.

  Two ways to ask for a tyExtended node's value:
    X80EmitValue(n)  the ten bytes: mantissa in rax, sign and exponent in edx
    IREmitNode(n)    double bits in rax, the model of every other float
  A consumer that knows the type uses the first; one that does not gets the
  second, rounded once, as it always did. So an arm missing here costs
  precision, never a garbage register.

  Loads and stores move the ten bytes through the integer registers; only the
  operations use the x87 stack, which is empty between nodes (and so across
  calls). Clobbers rax, rcx, rdx and the machine stack below rsp.
  feature-c-long-double-arithmetic-is-a-doubles }

var
  X80CallNode: Integer = -1;   { the call whose st(0) result X80EmitValue wants whole }

function X80Tk(n: Integer): Boolean;
begin
  Result := (n >= 0) and (IntToTypeKind(IRTk[n]) = tyExtended) and
            (IRKind[n] <> IR_INDEX) and (IRKind[n] <> IR_FIELD) and (IRKind[n] <> IR_LEA);
end;

function X80Sym(sym: Integer): Boolean;
begin
  Result := (sym >= 0) and (Syms[sym].TypeKind = tyExtended) and (not Syms[sym].IsArray) and
            (Syms[sym].Kind in [skGlobal, skLocal, skParam]);
end;

function X80CmpOp(op: Integer): Boolean;
begin
  Result := (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or (op = Ord(tkLe)) or
            (op = Ord(tkGt)) or (op = Ord(tkGe));
end;

{ the argument of the one-operand intrinsic call n, or -1 }
function X80IntrinsicArg(n, id: Integer): Integer;
begin
  Result := -1;
  if (IRKind[n] = IR_CALL) and (IRA[n] = -id) and (IRB[n] >= 0) then Result := IRA[IRB[n]];
end;

{ Does n PRODUCE a long double this file can compute whole? }
function X80Produces(n: Integer): Boolean;
var op: Integer;
begin
  Result := False;
  if not X80Tk(n) then Exit;
  case IRKind[n] of
    IR_CONST_INT, IR_LOAD_MEM: Result := True;
    IR_LOAD_SYM: Result := X80Sym(IRA[n]);
    IR_NEG: Result := True;
    IR_BINOP:
      begin
        op := IRC[n];
        Result := (op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar)) or (op = Ord(tkSlash));
      end;
    IR_CALL:
      if IRA[n] >= 0 then Result := Procs[IRA[n]].RetType = tyExtended
      else
      begin
        op := X80IntrinsicArg(n, 206);       { an integer converted }
        Result := (op >= 0) and (TypeIsOrdinal(IntToTypeKind(IRTk[op])) or
                                 TypeIsInt128(IntToTypeKind(IRTk[op])));
      end;
    IR_CALL_IND: Result := True;
  end;
end;

{ Is node emitted here when IREmitNode meets it? }
function X80Claims(node: Integer): Boolean;
var dst: TTypeKind;
begin
  Result := False;
  if not CProgramMode then Exit;
  case IRKind[node] of
    IR_CONST_INT, IR_LOAD_MEM, IR_LOAD_SYM, IR_NEG:
      Result := X80Produces(node);
    IR_BINOP:
      Result := X80Produces(node) or
                (X80CmpOp(IRC[node]) and (X80Tk(IRA[node]) or X80Tk(IRB[node])));
    IR_CALL:
      if IRA[node] < 0 then
        Result := X80Produces(node) or X80Produces(X80IntrinsicArg(node, 203));
    IR_STORE_SYM:
      if X80Sym(IRA[node]) then Result := True
      else if X80Produces(IRB[node]) and not Syms[IRA[node]].IsArray then
      begin
        dst := Syms[IRA[node]].TypeKind;
        Result := (dst = tySingle) or (IsIntTypeKind(dst) and not TypeIsInt128(dst));
      end;
    IR_STORE_MEM:
      begin
        dst := IntToTypeKind(IRTk[node]);
        Result := (dst = tyExtended) or
                  (X80Produces(IRB[node]) and
                   ((dst = tySingle) or (IsIntTypeKind(dst) and not TypeIsInt128(dst))));
      end;
  end;
end;

procedure X80Push;
begin
  EmitAsmX64(['push rdx', 'push rax']);
end;

{ the ten bytes at [rsp] back into the registers, 16 bytes popped }
procedure X80Pop;
begin
  EmitAsmX64(['pop rax', 'pop rdx', 'movzx edx, dx']);
end;

procedure X80FldStack(disp: Integer);
begin
  if disp = 0 then begin EmitB($DB); EmitB($2C); EmitB($24); end                { fldt [rsp] }
  else begin EmitB($DB); EmitB($6C); EmitB($24); EmitB(disp); end;              { fldt [rsp+disp8] }
end;

procedure X80FstpStack;
begin
  EmitB($DB); EmitB($3C); EmitB($24);                                           { fstpt [rsp] }
end;

{ double bits in rax -> the ten bytes }
procedure X80FromDoubleRax;
begin
  EmitAsmX64(['push rax']);
  EmitB($DD); EmitB($04); EmitB($24);                                           { fldl [rsp] }
  EmitAsmX64(['push rax']);
  X80FstpStack;
  X80Pop;
end;

{ the ten bytes -> double bits in rax }
procedure X80ToDoubleRax;
begin
  X80Push;
  X80FldStack(0);
  EmitAsmX64(['pop rax']);
  EmitB($DD); EmitB($1C); EmitB($24);                                           { fstpl [rsp] }
  EmitAsmX64(['pop rax']);
end;

{ the ten bytes -> a float's 32 bits in eax, rounded once }
procedure X80ToSingleEax;
begin
  X80Push;
  X80FldStack(0);
  EmitAsmX64(['pop rax']);
  EmitB($D9); EmitB($1C); EmitB($24);                                           { fstps [rsp] }
  EmitAsmX64(['pop rax', 'mov eax, eax']);
end;

{ the ten bytes -> a 64-bit integer in rax, toward zero. xmm0 gets the value
  as a double, which EmitF2ISaturateX64 looks at when rax is the x87's
  "integer indefinite", the same INT64_MIN that cvttsd2si gives. }
procedure X80ToInt64Rax;
begin
  X80Push;
  X80FldStack(0);
  X80FldStack(0);
  EmitB($DD); EmitB($0C); EmitB($24);                                           { fisttpll [rsp] }
  EmitB($DD); EmitB($5C); EmitB($24); EmitB($08);                               { fstpl [rsp+8] }
  EmitAsmX64(['pop rax', 'movsd xmm0, [rsp]', 'pop rcx']);
end;

{ an integer in rax -> the ten bytes }
procedure X80FromIntRax(tk: TTypeKind);
begin
  AsmScopeBegin;
  if (tk = tyUInt64) or (tk = tyNativeUInt) then
    EmitAsmX64([
      'mov edx, 16446',                { 16383 + 63: the top bit is the leading one }
      'test rax, rax',
      'js done']);
  EmitAsmX64(['push rax']);
  EmitB($DF); EmitB($2C); EmitB($24);                                           { fildq [rsp] }
  EmitAsmX64(['push rax']);
  X80FstpStack;
  X80Pop;
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

{ the ten bytes -> an __int128 in rdx:rax, toward zero }
procedure X80ToI128;
begin
  AsmScopeBegin;
  EmitAsmX64([
    'mov r11, rdx',                  { the sign, in bit 15 }
    'mov ecx, edx',
    'and ecx, 32767',
    'xor edx, edx',
    'cmp ecx, 16446',                { the value is mantissa * 2^(ecx - 16446) }
    'jae up',
    'mov r10d, 16446',
    'sub r10d, ecx',
    'mov ecx, r10d',
    'cmp ecx, 64',
    'jae zero',
    'shr rax, cl',
    'jmp sign',
  'zero:',
    'xor eax, eax',
    'jmp done',
  'up:',
    'sub ecx, 16446',
    'cmp ecx, 64',
    'jae wide',
    'shld rdx, rax, cl',
    'shl rax, cl',
    'jmp sign',
  'wide:',
    'sub ecx, 64',
    'mov rdx, rax',
    'shl rdx, cl',
    'xor eax, eax',
  'sign:',
    'shl r11, 48',
    'test r11, r11',
    'jns done',
    'neg rax',
    'adc rdx, 0',
    'neg rdx',
  'done:']);
  AsmScopeEnd;
end;

{ an __int128 in rdx:rax -> the ten bytes: both halves are exact, and their sum
  is rounded once }
procedure X80FromI128(signed: Boolean);
begin
  EmitAsmX64(['push rax', 'mov rax, rdx']);
  if signed then X80FromIntRax(tyInt64) else X80FromIntRax(tyUInt64);
  AsmScopeBegin;
  EmitAsmX64(['test rax, rax', 'je none', 'add edx, 64', 'none:']);             { hi * 2^64 }
  AsmScopeEnd;
  X80Push;
  EmitAsmX64(['mov rax, [rsp+16]']);
  X80FromIntRax(tyUInt64);
  X80Push;
  X80FldStack(0);
  X80FldStack(16);
  EmitB($DE); EmitB($C1);                                                       { faddp }
  EmitAsmX64(['add rsp, 24']);
  X80FstpStack;
  X80Pop;
end;

procedure X80LoadSym(sym: Integer);
begin
  if Syms[sym].Kind = skGlobal then
  begin
    EmitAsmX64(['mov rax, [@glob]', Syms[sym].Offset]);
    EmitAsmX64(['mov rdx, [@glob]', Syms[sym].Offset + 8]);
    EmitAsmX64(['movzx edx, dx']);
  end
  else if (Syms[sym].Kind = skParam) and Syms[sym].IsRef then
    EmitAsmX64(['mov rcx, [rbp+%]', Syms[sym].Offset, 'mov rax, [rcx]', 'movzx rdx, word [rcx+8]'])
  else
    EmitAsmX64(['mov rax, [rbp+%]', Syms[sym].Offset, 'movzx rdx, word [rbp+%]', Syms[sym].Offset + 8]);
end;

procedure X80StoreSym(sym: Integer);
begin
  if Syms[sym].Kind = skGlobal then
  begin
    EmitAsmX64(['mov [@glob], rax', Syms[sym].Offset]);
    EmitAsmX64(['mov [@glob], rdx', Syms[sym].Offset + 8]);
  end
  else if (Syms[sym].Kind = skParam) and Syms[sym].IsRef then
    EmitAsmX64(['mov rcx, [rbp+%]', Syms[sym].Offset, 'mov [rcx], rax', 'mov [rcx+8], dx'])
  else
    EmitAsmX64(['mov [rbp+%], rax', Syms[sym].Offset, 'mov [rbp+%], dx', Syms[sym].Offset + 8]);
end;

{ Both operands on the machine stack: L at [rsp+16], R at [rsp]. }
procedure X80EmitOperands(node: Integer);
begin
  X80EmitValue(IRA[node]);
  X80Push;
  X80EmitValue(IRB[node]);
  X80Push;
end;

procedure X80EmitArith(node: Integer);
var op: Integer;
begin
  op := IRC[node];
  X80EmitOperands(node);
  X80FldStack(16);
  X80FldStack(0);
  EmitB($DE);
  if op = Ord(tkPlus) then EmitB($C1)                                           { faddp }
  else if op = Ord(tkStar) then EmitB($C9)                                      { fmulp }
  else if op = Ord(tkMinus) then EmitB($E9)                                     { fsubp: L - R }
  else EmitB($F9);                                                              { fdivp: L / R }
  EmitAsmX64(['add rsp, 16']);
  X80FstpStack;
  X80Pop;
end;

{ L op R as 0 or 1. Ordered through "above", which is false for a NaN. }
procedure X80EmitCompare(node: Integer);
var op: Integer; swap: Boolean;
begin
  op := IRC[node];
  X80EmitOperands(node);
  swap := (op = Ord(tkLt)) or (op = Ord(tkLe));
  if swap then begin X80FldStack(16); X80FldStack(0); end                       { st0 = R }
  else begin X80FldStack(0); X80FldStack(16); end;                              { st0 = L }
  EmitB($DF); EmitB($E9);                                                       { fucomip st0, st1 }
  EmitB($DD); EmitB($D8);                                                       { fstp st0 }
  if (op = Ord(tkLt)) or (op = Ord(tkGt)) then EmitAsmX64(['seta al'])
  else if (op = Ord(tkLe)) or (op = Ord(tkGe)) then EmitAsmX64(['setae al'])
  else if op = Ord(tkEq) then EmitAsmX64(['setz al', 'setnp cl', 'and al, cl'])
  else EmitAsmX64(['setnz al', 'setp cl', 'or al, cl']);
  EmitAsmX64(['movzx eax, al', 'add rsp, 32']);
end;

{ n's value as the ten bytes, whatever its type. }
procedure X80EmitValue(n: Integer);
var tk: TTypeKind; m: Int64; e, outer: Integer;
begin
  tk := IntToTypeKind(IRTk[n]);
  if not X80Produces(n) then
  begin
    IREmitNode(n);
    if TypeIsInt128(tk) then
      X80FromI128(tk = tyInt128)
    else if TypeIsFloat(tk) then X80FromDoubleRax
    else X80FromIntRax(tk);
    Exit;
  end;
  case IRKind[n] of
    IR_CONST_INT:
      begin
        if IRC[n] > 0 then begin m := X80LitM[IRC[n] - 1]; e := X80LitE[IRC[n] - 1]; end
        else X80FromDoubleBits(IRIVal[n], m, e);
        MovRaxImm(m);
        EmitAsmX64(['mov edx, %', e]);
      end;
    IR_LOAD_SYM: X80LoadSym(IRA[n]);
    IR_LOAD_MEM:
      begin
        IREmitNode(IRA[n]);
        EmitAsmX64(['movzx rdx, word [rax+8]', 'mov rax, [rax]']);
      end;
    IR_NEG:
      begin
        X80EmitValue(IRA[n]);
        EmitAsmX64(['xor edx, 32768']);
      end;
    IR_BINOP: X80EmitArith(n);
    IR_CALL, IR_CALL_IND:
      if (IRKind[n] = IR_CALL) and (IRA[n] < 0) then
      begin
        m := X80IntrinsicArg(n, 206);
        IREmitNode(m);
        if TypeIsInt128(IntToTypeKind(IRTk[m])) then X80FromI128(IntToTypeKind(IRTk[m]) = tyInt128)
        else X80FromIntRax(IntToTypeKind(IRTk[m]));
      end
      else
      begin
        { an argument can be such a call too, so the outer one's mark is kept }
        outer := X80CallNode;
        X80CallNode := n;
        IREmitNode(n);
        if X80CallNode = n then X80FromDoubleRax;   { no st(0) result was taken: double bits }
        X80CallNode := outer;
      end;
  end;
end;

{ After a call returning long double: st(0) into the ten bytes for
  X80EmitValue, else into double bits as everywhere. }
procedure X80TakeSt0(node: Integer);
begin
  if X80CallNode <> node then begin EmitX87PopSt0ToRax; Exit; end;
  X80CallNode := -1;
  EmitAsmX64(['sub rsp, 16']);
  X80FstpStack;
  X80Pop;
end;

{ A long double MEMORY argument: 16 bytes pushed. }
procedure X80PushArg(n: Integer);
begin
  X80EmitValue(n);
  X80Push;
end;

procedure X80EmitNode(node: Integer);
var dst: TTypeKind; saved: Boolean; size: Integer;
begin
  case IRKind[node] of
    IR_STORE_SYM:
      begin
        if RetStoreWatch = IRA[node] then RetStoreWatch := -1;
        X80EmitValue(IRB[node]);
        dst := Syms[IRA[node]].TypeKind;
        if dst = tyExtended then X80StoreSym(IRA[node])
        else
        begin
          if dst = tySingle then
          begin
            X80ToSingleEax;
            EmitAsmX64(['movd xmm0, eax', 'cvtss2sd xmm0, xmm0']);
          end
          else X80ToInt64Rax;
          EmitStoreVar(IRA[node]);
        end;
      end;
    IR_STORE_MEM:
      begin
        dst := IntToTypeKind(IRTk[node]);
        X80EmitValue(IRB[node]);
        if dst = tyExtended then EmitAsmX64(['push rdx'])
        else if dst = tySingle then X80ToSingleEax
        else X80ToInt64Rax;
        EmitAsmX64(['push rax']);
        saved := InLValueWrite;
        InLValueWrite := True;
        IREmitNode(IRA[node]);
        InLValueWrite := saved;
        EmitAsmX64(['pop rcx']);
        size := TypeSlotSize(dst);
        if dst = tyExtended then EmitAsmX64(['mov [rax], rcx', 'pop rcx', 'mov [rax+8], cx'])
        else if size = 1 then EmitAsmX64(['mov [rax], cl'])
        else if size = 2 then EmitAsmX64(['mov [rax], cx'])
        else if size = 4 then EmitAsmX64(['mov [rax], ecx'])
        else EmitAsmX64(['mov [rax], rcx']);
      end;
    IR_BINOP:
      if X80CmpOp(IRC[node]) then X80EmitCompare(node)
      else begin X80EmitValue(node); X80ToDoubleRax; end;
    IR_CALL:
      if X80Tk(node) then begin X80EmitValue(node); X80ToDoubleRax; end
      else
      begin
        X80EmitValue(X80IntrinsicArg(node, 203));
        X80ToInt64Rax;
        EmitF2ISaturateX64;
      end;
  else
    X80EmitValue(node);
    X80ToDoubleRax;
  end;
end;
