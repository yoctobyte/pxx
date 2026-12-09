{ Function body instantiation (CxtInstantiateFunc, compiler/cxx_template.inc):
  pattern bodies built as the parser leaves them, instantiated, and dumped.
  Each node prints as one line (kind, spelling, type). Each name prints what
  lookup from its position in the COPY finds (decl kind and type), which
  shows that the cloned scopes are wired up. The cases:
    template<class T, int N> T scale(T x) { T r = x * N; return r; }        scale<double, 3>
    template<class... Ts> long sum(Ts... a)
      { return sizeof...(Ts) + (a + ... + 0) + f(a...); }                    sum<int, long>
    template<class T> struct Box { T v; T get() const; };
    template<class T> T Box<T>::get() const { T t = v; return t; }          Box<int>::get
  Then a template argument list substituted (CxtSubstArgs): Ts*..., Ns...
  and N under bound packs.
  `f` stays unresolved: nothing declares it, and sema resolves calls.
  sema (workstream A) compiles real templates end to end through this; the
  rows cpp_function_templates / cpp_class_templates check that against g++. }
program cxx_instantiate;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}

var
  i32, i64, dbl, vd: Integer;
  CurT: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function N(kind: Integer): Integer; begin Result := CtNode(kind, 0); end;
function Name(const s: AnsiString): Integer; begin Result := N(cnkName); CtNStr[Result] := s; end;
function Lit(v: Int64): Integer; begin Result := N(cnkIntLit); CtNIVal[Result] := v; CtNType[Result] := i32; end;
function Bin(const op: AnsiString; a, b: Integer): Integer;
begin Result := N(cnkBinary); CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b; end;
function Ret(a: Integer): Integer; begin Result := N(cnkReturn); CtNA[Result] := a; end;

function Kids(n: Integer; const ks: array of Integer): Integer;
var i, last: Integer;
begin
  last := -1;
  for i := 0 to High(ks) do CtAddKid(n, ks[i], last);
  Result := n;
end;

{ `T name = init;` in block scope sc: the cnkDeclStmt }
function VarDecl(sc: Integer; const name: AnsiString; t, init: Integer): Integer;
var v, vn: Integer;
begin
  v := CtDecl(cdkVar, sc, name, 0); CtDType[v] := t; CtDBody[v] := init;
  vn := N(cnkVarDecl); CtNDecl[vn] := v; CtNA[vn] := init; CtNIVal[vn] := 1;
  Result := Kids(N(cnkDeclStmt), [vn]);
end;

function Tmpl(const name: AnsiString): Integer;
begin
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, name, 0, cskTemplate);
  Result := CurT;
end;

function TP(kind: Integer; const name: AnsiString; idx: Integer; pack: Boolean): Integer;
begin
  Result := CtDecl(kind, CtDInner[CurT], name, 0);
  CtDIndex[Result] := idx;
  if pack then CtDFlags[Result] := cdfPack;
end;

function KindName(k: Integer): AnsiString;
begin
  case k of
    cnkCompound: Result := 'compound'; cnkDeclStmt: Result := 'declstmt'; cnkVarDecl: Result := 'vardecl';
    cnkReturn: Result := 'return'; cnkIntLit: Result := 'int'; cnkBoolLit: Result := 'bool';
    cnkName: Result := 'name'; cnkBinary: Result := 'binary'; cnkCall: Result := 'call';
    cnkFold: Result := 'fold'; cnkPackExpand: Result := 'expand'; cnkSizeofPack: Result := 'sizeof...';
    cnkMemInit: Result := 'meminit'; cnkSizeof: Result := 'sizeof';
  else
    Result := 'kind' + CtIntS(k);
  end;
end;

function TyS(t: Integer): AnsiString;
begin
  if t < 0 then Result := '-' else Result := CtTypeStr(t);
end;

function DKind(k: Integer): AnsiString;
begin
  case k of
    cdkVar: Result := 'var'; cdkParam: Result := 'param'; cdkField: Result := 'field';
    cdkFunc: Result := 'func'; cdkTValueParm: Result := 'template-value-param';
    cdkTTypeParm: Result := 'template-type-param';
  else
    Result := 'decl' + CtIntS(k);
  end;
end;

{ node n and its subtree; sc is the scope names at n are looked up from }
procedure Dump(n, depth, sc: Integer);
var s: AnsiString; k, d: Integer;
begin
  if n < 0 then Exit;
  if CtNScope[n] >= 0 then sc := CtNScope[n];
  s := StringOfChar(' ', depth * 2) + KindName(CtNKind[n]);
  if CtNOp[n] <> '' then s := s + ' ' + CtNOp[n];
  if CtNKind[n] = cnkIntLit then s := s + ' ' + CtIntS(CtNIVal[n]);
  if (CtNKind[n] = cnkSizeofPack) or (CtNKind[n] = cnkMemInit) then s := s + ' ' + CtNStr[n];
  if CtNKind[n] = cnkName then begin
    if CtNQual[n] >= 0 then d := CtLookupHere(CtNQual[n], CtNStr[n])
    else if CtNQual[n] = -2 then d := -1
    else d := CtLookup(sc, CtNStr[n]);
    s := s + ' ' + CtNStr[n];
    if CtNQual[n] = -2 then s := s + ' (dependent qualifier)';
    if CtNQual[n] >= 0 then s := s + ' (qualified)';
    s := s + ' -> ';
    if d < 0 then s := s + 'unresolved' else s := s + DKind(CtDKind[d]) + ' ' + TyS(CtDType[d]);
  end;
  if CtNType[n] >= 0 then s := s + ' : ' + TyS(CtNType[n]);
  if (CtNKind[n] = cnkSizeof) and (CtNType2[n] >= 0) then s := s + ' (' + TyS(CtNType2[n]) + ')';
  if CtNDecl[n] >= 0 then begin
    d := CtNDecl[n];
    s := s + ' decl ' + CtDName[d] + ' : ' + TyS(CtDType[d]);
    if (CtDKind[d] = cdkVar) and (CtDBody[d] <> CtNA[n]) then s := s + ' (init NOT shared)';
    if CtLookup(sc, CtDName[d]) <> d then s := s + ' (NOT found by lookup)';
  end;
  WriteLn(s);
  Dump(CtNA[n], depth + 1, sc); Dump(CtNB[n], depth + 1, sc); Dump(CtNC[n], depth + 1, sc);
  k := CtNKid[n];
  while k >= 0 do begin Dump(k, depth + 1, sc); k := CtNNext[k]; end;
end;

procedure ShowArgs(const title: AnsiString; l: Integer);
var i, a: Integer;
begin
  WriteLn('== ', title);
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if CtAKind[a] = 1 then WriteLn('type ', TyS(CtAType[a]))
    else if CtAKind[a] = 2 then WriteLn('value ', CtAVal[a])
    else WriteLn('kind ', CtAKind[a]);
  end;
end;

procedure Show(const title: AnsiString; spec: Integer);
var m: Integer;
begin
  WriteLn('== ', title);
  if not CxtInstantiateFunc(spec) then begin WriteLn('refused: ', CxtWhy); Exit; end;
  WriteLn('type ', TyS(CtDType[spec]));
  m := CtSFirst[CtDInner[spec]];
  while m >= 0 do begin
    WriteLn('param ', CtDName[m], ' : ', TyS(CtDType[m]));
    m := CtDNextInScope[m];
  end;
  if CtSParent[CtDInner[spec]] >= 0 then begin
    m := CtSOwner[CtSParent[CtDInner[spec]]];
    if m >= 0 then WriteLn('parameter scope in ', CtDName[m]) else WriteLn('parameter scope in the global scope');
  end;
  Dump(CtDBody[spec], 0, CtDInner[spec]);
  WriteLn('again ', CxtInstantiateFunc(spec));
end;

var
  tS, pT, pN, fS, ps, blk, x, tSum, pTs, fSum, a, tBox, pBT, box, bscope, get, tDef, pDT, def, dps, dblk, inst, m, fold, call, ex: Integer;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; i64 := CtTBuiltin[ctbLong]; dbl := CtTBuiltin[ctbDouble]; vd := CtTBuiltin[ctbVoid];

  { template<class T, int N> T scale(T x) { T r = x * N; return r; } }
  tS := Tmpl('scale');
  pT := TP(cdkTTypeParm, 'T', 0, False);
  pN := TP(cdkTValueParm, 'N', 1, False); CtDType[pN] := i32;
  fS := CtDeclScoped(cdkFunc, CtDInner[tS], 'scale', 0, cskFunc);
  CtDType[fS] := CtTyFunc(CtTyTParam(pT), L([CtTyTParam(pT)]), 0, 0, 0);
  CtDPattern[tS] := fS;
  ps := CtDInner[fS];
  x := CtDecl(cdkParam, ps, 'x', 0); CtDType[x] := CtTyTParam(pT);
  blk := CtScope(cskBlock, ps, -1);
  CtDBody[fS] := Kids(N(cnkCompound), [VarDecl(blk, 'r', CtTyTParam(pT), Bin('*', Name('x'), Name('N'))), Ret(Name('r'))]);
  CtNScope[CtDBody[fS]] := blk;
  Show('scale<double, 3>', CxtSpecialize(tS, L([CtArg(1, dbl, -1, -1, 0), CtArg(2, i32, -1, -1, 3)])));

  { template<class... Ts> long sum(Ts... a) { return sizeof...(Ts) + (a + ... + 0) + f(a...); } }
  tSum := Tmpl('sum');
  pTs := TP(cdkTTypeParm, 'Ts', 0, True);
  fSum := CtDeclScoped(cdkFunc, CtDInner[tSum], 'sum', 0, cskFunc);
  CtDType[fSum] := CtTyFunc(i64, L([CtTyPack(CtTyTParam(pTs))]), 0, 0, 0);
  CtDPattern[tSum] := fSum;
  ps := CtDInner[fSum];
  a := CtDecl(cdkParam, ps, 'a', 0); CtDType[a] := CtTyPack(CtTyTParam(pTs));
  blk := CtScope(cskBlock, ps, -1);
  fold := N(cnkFold); CtNOp[fold] := '+'; CtNA[fold] := Name('a'); CtNB[fold] := Lit(0);
  ex := N(cnkPackExpand); CtNA[ex] := Name('a');
  call := Kids(N(cnkCall), [ex]); CtNA[call] := Name('f');
  m := N(cnkSizeofPack); CtNStr[m] := 'Ts';
  CtDBody[fSum] := Kids(N(cnkCompound), [Ret(Bin('+', Bin('+', m, fold), call))]);
  CtNScope[CtDBody[fSum]] := blk;
  Show('sum<int, long>', CxtSpecialize(tSum, L([CtArg(4, L([CtArg(1, i32, -1, -1, 0), CtArg(1, i64, -1, -1, 0)]), -1, -1, 0)])));

  { template<class T> struct Box { T v; T get() const; }; }
  tBox := Tmpl('Box');
  pBT := TP(cdkTTypeParm, 'T', 0, False);
  box := CtDeclScoped(cdkClass, CtDInner[tBox], 'Box', 0, cskClass);
  CtDPattern[tBox] := box;
  bscope := CtDInner[box];
  m := CtDecl(cdkField, bscope, 'v', 0); CtDType[m] := CtTyTParam(pBT);
  get := CtDeclScoped(cdkFunc, bscope, 'get', 0, cskFunc);
  CtDType[get] := CtTyFunc(CtTyTParam(pBT), L([]), 0, CtCvConst, 0);
  { template<class T> T Box<T>::get() const { T t = v; return t; } : out of line,
    its own template scope and T, linked to the member by CtDPrev }
  tDef := CtDeclScoped(cdkTemplate, CtGlobal, 'get', 0, cskTemplate);
  pDT := CtDecl(cdkTTypeParm, CtDInner[tDef], 'T', 0); CtDIndex[pDT] := 0;
  def := CtDeclScoped(cdkFunc, CtDInner[tDef], 'get', 0, cskFunc);
  CtDType[def] := CtTyFunc(CtTyTParam(pDT), L([]), 0, CtCvConst, 0);
  CtDPrev[def] := get;
  dps := CtDInner[def];
  dblk := CtScope(cskBlock, dps, -1);
  CtDBody[def] := Kids(N(cnkCompound), [VarDecl(dblk, 't', CtTyTParam(pDT), Name('v')), Ret(Name('t'))]);
  CtNScope[CtDBody[def]] := dblk;
  inst := CxtInstantiateClass(tBox, L([CtArg(1, i32, -1, -1, 0)]));
  m := CtSFirst[CtDInner[inst]];
  while (m >= 0) and (CtDName[m] <> 'get') do m := CtDNextInScope[m];
  Show('Box<int>::get', m);

  { template<class... Ts> long lsum(Ts... a) { return (1 - ... - a); }: a binary
    left fold, which the parser keeps in source order (A = 1, B = a) }
  tSum := Tmpl('lsum');
  pTs := TP(cdkTTypeParm, 'Ts', 0, True);
  fSum := CtDeclScoped(cdkFunc, CtDInner[tSum], 'lsum', 0, cskFunc);
  CtDType[fSum] := CtTyFunc(i64, L([CtTyPack(CtTyTParam(pTs))]), 0, 0, 0);
  CtDPattern[tSum] := fSum;
  ps := CtDInner[fSum];
  a := CtDecl(cdkParam, ps, 'a', 0); CtDType[a] := CtTyPack(CtTyTParam(pTs));
  blk := CtScope(cskBlock, ps, -1);
  fold := N(cnkFold); CtNOp[fold] := '-'; CtNA[fold] := Lit(1); CtNB[fold] := Name('a');
  CtDBody[fSum] := Kids(N(cnkCompound), [Ret(fold)]);
  CtNScope[CtDBody[fSum]] := blk;
  Show('lsum<int, long>', CxtSpecialize(tSum, L([CtArg(4, L([CtArg(1, i32, -1, -1, 0), CtArg(1, i64, -1, -1, 0)]), -1, -1, 0)])));

  { template argument lists: Ts*..., Ns... and N under Ts = {int, long}, Ns = {1, 2}, N = 7 }
  tS := Tmpl('args');
  pTs := TP(cdkTTypeParm, 'Ts', 0, True);
  pN := TP(cdkTValueParm, 'Ns', 1, True); CtDType[pN] := CtTyPack(i32);
  pT := TP(cdkTValueParm, 'N', 2, False); CtDType[pT] := i32;
  CxtPushCtx(CxtParams(tS), L([CtArg(4, L([CtArg(1, i32, -1, -1, 0), CtArg(1, i64, -1, -1, 0)]), -1, -1, 0),
                               CtArg(4, L([CtArg(2, i32, -1, -1, 1), CtArg(2, i32, -1, -1, 2)]), -1, -1, 0),
                               CtArg(2, i32, -1, -1, 7)]));
  ex := N(cnkPackExpand); CtNA[ex] := Name('Ns');
  ShowArgs('<Ts*..., Ns..., N, double>', CxtSubstArgs(L([CtArg(1, CtTyPack(CtTyPtr(CtTyTParam(pTs))), -1, -1, 0),
    CtArg(2, -1, ex, -1, 0), CtArg(2, -1, Name('N'), -1, 0), CtArg(1, dbl, -1, -1, 0)])));
  CxtPopCtx;

  { template<class T, int N = 4> struct Arr { T items[N]; T first; Arr &self(); Arr(T v) : first(v) {} };
    as the parser leaves it: the bound an expression (CtTN = -2 - node), the
    default in CtDBody, the mem-initializers in the body's CtNList }
  tS := Tmpl('Arr');
  pT := TP(cdkTTypeParm, 'T', 0, False);
  pN := TP(cdkTValueParm, 'N', 1, False); CtDType[pN] := i32; CtDBody[pN] := Lit(4);
  box := CtDeclScoped(cdkClass, CtDInner[tS], 'Arr', 0, cskClass);
  CtDPattern[tS] := box;
  bscope := CtDInner[box];
  m := CtDecl(cdkField, bscope, 'items', 0);
  CtDType[m] := CtTyArray(CtTyTParam(pT), -2 - Name('N'));
  m := CtDecl(cdkField, bscope, 'first', 0); CtDType[m] := CtTyTParam(pT);
  { Arr &self(); : the injected class name, as the parser gives it }
  m := CtDeclScoped(cdkFunc, bscope, 'self', 0, cskFunc);
  CtDType[m] := CtTyFunc(CtTyLRef(CtTySpecial(tS, -1)), L([]), 0, 0, 0);
  get := CtDeclScoped(cdkFunc, bscope, 'Arr', 0, cskFunc);
  CtDType[get] := CtTyFunc(vd, L([CtTyTParam(pT)]), 0, 0, 0);
  a := CtDecl(cdkParam, CtDInner[get], 'v', 0); CtDType[a] := CtTyTParam(pT);
  blk := CtScope(cskBlock, CtDInner[get], -1);
  CtDBody[get] := N(cnkCompound); CtNScope[CtDBody[get]] := blk;
  m := N(cnkMemInit); CtNStr[m] := 'first';
  CtNList[CtDBody[get]] := Kids(N(cnkCompound), [Kids(m, [Name('v')])]);
  inst := CxtInstantiateClass(tS, L([CtArg(1, i32, -1, -1, 0)]));
  ShowArgs('Arr<int> arguments', CtDTArgs[inst]);
  m := CtSFirst[CtDInner[inst]];
  while m >= 0 do begin
    if CtDKind[m] = cdkField then WriteLn('field ', CtDName[m], ' : ', TyS(CtDType[m]));
    if CtDName[m] = 'self' then WriteLn('self : ', TyS(CtDType[m]), ' (the instance: ',
      CtTDecl[CtNonRef(CtTSub[CtDType[m]])] = inst, ')');
    if CtDName[m] = 'Arr' then get := m;
    m := CtDNextInScope[m];
  end;
  WriteLn('instantiate ctor ', CxtInstantiateFunc(get));
  WriteLn('mem-initializers:');
  Dump(CtNList[CtDBody[get]], 1, CtDInner[get]);

  { template<class A> struct traits {
      template<class U> struct rebind { typedef U *other; typedef A outer; };
      template<class U> using ref = U &; };
    template<class T, class A> struct VB {
      typedef typename traits<A>::template rebind<T>::other ptr;
      typedef typename traits<A>::template rebind<T>::outer out;
      typedef typename traits<A>::template ref<T> rf; };
    VB<int, char>: member templates of a class template instance, used
    through typename Q::template name<args> (std::allocator_traits' rebind) }
  tS := Tmpl('traits');
  pT := TP(cdkTTypeParm, 'A', 0, False);
  box := CtDeclScoped(cdkClass, CtDInner[tS], 'traits', 0, cskClass);
  CtDPattern[tS] := box;
  bscope := CtDInner[box];
  tDef := CtDeclScoped(cdkTemplate, bscope, 'rebind', 0, cskTemplate);
  pDT := CtDecl(cdkTTypeParm, CtDInner[tDef], 'U', 0); CtDIndex[pDT] := 0; CtDDepth[pDT] := 1;
  def := CtDeclScoped(cdkClass, CtDInner[tDef], 'rebind', 0, cskClass);
  CtDPattern[tDef] := def;
  m := CtDecl(cdkTypedef, CtDInner[def], 'other', 0); CtDType[m] := CtTyPtr(CtTyTParam(pDT));
  m := CtDecl(cdkTypedef, CtDInner[def], 'outer', 0); CtDType[m] := CtTyTParam(pT);
  tDef := CtDeclScoped(cdkTemplate, bscope, 'ref', 0, cskTemplate);
  pDT := CtDecl(cdkTTypeParm, CtDInner[tDef], 'U', 0); CtDIndex[pDT] := 0; CtDDepth[pDT] := 1;
  m := CtDecl(cdkTypedef, CtDInner[tDef], 'ref', 0); CtDType[m] := CtTyLRef(CtTyTParam(pDT));
  CtDPattern[tDef] := m;
  x := tS;
  tS := Tmpl('VB');
  pT := TP(cdkTTypeParm, 'T', 0, False);
  pN := TP(cdkTTypeParm, 'A', 1, False);
  box := CtDeclScoped(cdkClass, CtDInner[tS], 'VB', 0, cskClass);
  CtDPattern[tS] := box;
  m := CtDecl(cdkTypedef, CtDInner[box], 'ptr', 0);
  CtDType[m] := CtTyDependent(CtTySpecial(x, L([CtArg(1, CtTyTParam(pN), -1, -1, 0)])), 'rebind', L([CtArg(1, CtTyTParam(pT), -1, -1, 0)]));
  CtDType[m] := CtTyDependent(CtDType[m], 'other', -1);
  m := CtDecl(cdkTypedef, CtDInner[box], 'out', 0);
  CtDType[m] := CtTyDependent(CtTyDependent(CtTySpecial(x, L([CtArg(1, CtTyTParam(pN), -1, -1, 0)])), 'rebind',
    L([CtArg(1, CtTyTParam(pT), -1, -1, 0)])), 'outer', -1);
  m := CtDecl(cdkTypedef, CtDInner[box], 'rf', 0);
  CtDType[m] := CtTyDependent(CtTySpecial(x, L([CtArg(1, CtTyTParam(pN), -1, -1, 0)])), 'ref', L([CtArg(1, CtTyTParam(pT), -1, -1, 0)]));
  inst := CxtInstantiateClass(tS, L([CtArg(1, i32, -1, -1, 0), CtArg(1, CtTBuiltin[ctbChar], -1, -1, 0)]));
  WriteLn('== VB<int, char>');
  m := CtSFirst[CtDInner[inst]];
  while m >= 0 do begin WriteLn('typedef ', CtDName[m], ' : ', TyS(CtDType[m])); m := CtDNextInScope[m]; end;

  { template<class T> struct nt { static const int d; };
    template<class T> int bw(T x) { return nt<T>::d; }: the dependent
    qualifier becomes nt<int>'s scope }
  tS := Tmpl('nt');
  pT := TP(cdkTTypeParm, 'T', 0, False);
  box := CtDeclScoped(cdkClass, CtDInner[tS], 'nt', 0, cskClass);
  CtDPattern[tS] := box;
  m := CtDecl(cdkVar, CtDInner[box], 'd', 0); CtDType[m] := CtTyCv(i32, CtCvConst); CtDFlags[m] := cdfStatic;
  a := N(cnkSizeof); CtNType2[a] := CtTyTParam(pT);
  CtDBody[m] := Bin('*', a, Lit(8));
  x := tS;
  tS := Tmpl('bw');
  pT := TP(cdkTTypeParm, 'T', 0, False);
  fS := CtDeclScoped(cdkFunc, CtDInner[tS], 'bw', 0, cskFunc);
  CtDType[fS] := CtTyFunc(i32, L([CtTyTParam(pT)]), 0, 0, 0);
  CtDPattern[tS] := fS;
  ps := CtDInner[fS];
  a := CtDecl(cdkParam, ps, 'x', 0); CtDType[a] := CtTyTParam(pT);
  blk := CtScope(cskBlock, ps, -1);
  a := Name('d'); CtNQual[a] := -2; CtNType2[a] := CtTySpecial(x, L([CtArg(1, CtTyTParam(pT), -1, -1, 0)]));
  CtDBody[fS] := Kids(N(cnkCompound), [Ret(a)]);
  CtNScope[CtDBody[fS]] := blk;
  Show('bw<int>', CxtSpecialize(tS, L([CtArg(1, i32, -1, -1, 0)])));
  { the static member's initializer, instantiated on use: sizeof(int) * 8 }
  inst := CxtInstantiateClass(x, L([CtArg(1, i32, -1, -1, 0)]));
  m := CtLookupHere(CtDInner[inst], 'd');
  WriteLn('== nt<int>::d');
  WriteLn('before ', CtDBody[m] >= 0);
  WriteLn('instantiated ', CxtInstantiateFunc(m));
  Dump(CtDBody[m], 0, CtDInner[inst]);

  { template<int N> struct w { enum { width = N, next }; }; w<64>: the
    enumerators belong to w<64>'s own enum and carry no body; the evaluator
    values them from the pattern's initializers (row cxx_constexpr) }
  tS := Tmpl('w');
  pN := TP(cdkTValueParm, 'N', 0, False); CtDType[pN] := i32;
  box := CtDeclScoped(cdkClass, CtDInner[tS], 'w', 0, cskClass);
  CtDPattern[tS] := box;
  def := CtDeclScoped(cdkEnum, CtDInner[box], '', 0, cskEnum);
  m := CtDecl(cdkEnumerator, CtDInner[box], 'width', 0); CtDType[m] := CtTyEnum(def); CtDTarget[m] := def; CtDBody[m] := Name('N');
  m := CtDecl(cdkEnumerator, CtDInner[box], 'next', 0); CtDType[m] := CtTyEnum(def); CtDTarget[m] := def;
  inst := CxtInstantiateClass(tS, L([CtArg(2, i32, -1, -1, 64)]));
  WriteLn('== w<64>');
  m := CtSFirst[CtDInner[inst]];
  while m >= 0 do begin
    if CtDKind[m] = cdkEnumerator then begin
      Write('enumerator ', CtDName[m]);
      if (CtDTarget[m] >= 0) and (CtDScope[CtDTarget[m]] = CtDInner[inst]) then Write(' of the instance''s enum')
      else Write(' of ANOTHER enum');
      if CtDBody[m] >= 0 then Write(' with a body (sema would analyse the pattern''s)')
      else if CtDPattern[m] >= 0 then Write(', valued from the pattern''s initializer');
      WriteLn;
    end;
    m := CtDNextInScope[m];
  end;

  { a template without a definition }
  tS := Tmpl('decl_only');
  pT := TP(cdkTTypeParm, 'T', 0, False);
  fS := CtDeclScoped(cdkFunc, CtDInner[tS], 'decl_only', 0, cskFunc);
  CtDType[fS] := CtTyFunc(vd, L([CtTyTParam(pT)]), 0, 0, 0);
  CtDPattern[tS] := fS;
  Show('decl_only<int>', CxtSpecialize(tS, L([CtArg(1, i32, -1, -1, 0)])));
end.
