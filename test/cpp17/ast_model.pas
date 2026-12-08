{ The C++17 frontend's shared model (compiler/cxx_ast.inc): types are
  interned (equal structure = equal handle), cv and reference collapsing
  follow the standard, lookup finds the innermost and newest declaration,
  overloads chain, nodes keep their children in order. }
program ast_model;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}

procedure Check(const what: AnsiString; ok: Boolean);
begin
  if ok then WriteLn('ok   ', what) else WriteLn('FAIL ', what);
end;

var
  i32, ci32, p1, p2, f1, f2, ns, nsd, cls, clsd, fA, fB, g, blk, local, n, last, k, lst1, lst2: Integer;
  ok: Boolean;
begin
  CtReset;
  i32 := CtTBuiltin[ctbInt];
  Check('builtin interned', CtTyBuiltin(ctbInt) = i32);
  ci32 := CtTyCv(i32, CtCvConst);
  Check('const int differs from int', ci32 <> i32);
  Check('const const int = const int', CtTyCv(ci32, CtCvConst) = ci32);
  Check('unqual(const int) = int', CtUnqual(ci32) = i32);
  p1 := CtTyPtr(ci32);
  p2 := CtTyPtr(CtTyCv(CtTyBuiltin(ctbInt), CtCvConst));
  Check('pointer to const int interned', p1 = p2);
  Check('print ' + CtTypeStr(CtTyCv(p1, CtCvConst)), CtTypeStr(CtTyCv(p1, CtCvConst)) = 'ptr(int const) const');
  Check('T& & = T&', CtTyLRef(CtTyLRef(i32)) = CtTyLRef(i32));
  Check('T&& & = T&', CtTyLRef(CtTyRRef(i32)) = CtTyLRef(i32));
  Check('T& && = T&', CtTyRRef(CtTyLRef(i32)) = CtTyLRef(i32));
  Check('T&& && = T&&', CtTyRRef(CtTyRRef(i32)) = CtTyRRef(i32));
  Check('cv on a reference is dropped', CtTyCv(CtTyLRef(i32), CtCvConst) = CtTyLRef(i32));
  Check('cv on an array goes to the element',
        CtTyCv(CtTyArray(i32, 3), CtCvConst) = CtTyArray(ci32, 3));
  { function types: lists compare by contents }
  lst1 := CtList(2); CtListSet(lst1, 0, i32); CtListSet(lst1, 1, p1);
  lst2 := CtList(2); CtListSet(lst2, 0, i32); CtListSet(lst2, 1, p1);
  f1 := CtTyFunc(CtTBuiltin[ctbVoid], lst1, 0, 0, 0);
  f2 := CtTyFunc(CtTBuiltin[ctbVoid], lst2, 0, 0, 0);
  Check('function types by contents', f1 = f2);
  Check('variadic differs', CtTyFunc(CtTBuiltin[ctbVoid], lst1, ctfVariadic, 0, 0) <> f1);
  Check('print ' + CtTypeStr(f1), CtTypeStr(f1) = 'func(int, ptr(int const)) -> void');

  { scopes: namespace geo { struct Pt; void f(int); void f(double); } }
  nsd := CtDeclScoped(cdkNamespace, CtGlobal, 'geo', 0, cskNamespace);
  ns := CtDInner[nsd];
  clsd := CtDeclScoped(cdkClass, ns, 'Pt', 0, cskClass);
  cls := CtTyClass(clsd);
  Check('print ' + CtTypeStr(CtTyLRef(CtTyCv(cls, CtCvConst))), CtTypeStr(CtTyLRef(CtTyCv(cls, CtCvConst))) = 'ref(geo::Pt const)');
  fA := CtDecl(cdkFunc, ns, 'f', 0);
  fB := CtDecl(cdkFunc, ns, 'f', 0);
  Check('lookup finds the newest overload', CtLookupHere(ns, 'f') = fB);
  Check('overloads chain', CtDShadow[fB] = fA);
  Check('not visible from global', CtLookup(CtGlobal, 'f') = -1);
  g := CtDecl(cdkVar, CtGlobal, 'f', 0);
  blk := CtScope(cskBlock, CtDInner[clsd], -1);
  Check('inner scope sees enclosing namespace first', CtLookup(blk, 'f') = fB);
  local := CtDecl(cdkVar, blk, 'f', 0);
  Check('a local hides it', CtLookup(blk, 'f') = local);
  Check('global still the global', CtLookup(CtGlobal, 'f') = g);
  Check('member chain order', (CtSFirst[ns] = clsd) and (CtDNextInScope[clsd] = fA) and (CtDNextInScope[fA] = fB));

  { many decls: the name index survives rehashing }
  for k := 0 to 5000 do CtDecl(cdkVar, ns, 'v' + CtIntS(k), 0);
  ok := True;
  for k := 0 to 5000 do
    if CtDName[CtLookupHere(ns, 'v' + CtIntS(k))] <> 'v' + CtIntS(k) then ok := False;
  Check('5001 names after rehash', ok and (CtLookupHere(ns, 'f') = fB) and (CtDShadow[fB] = fA));
  { many types too }
  ok := True;
  p1 := i32;
  for k := 0 to 3000 do p1 := CtTyPtr(p1);
  p2 := i32;
  for k := 0 to 3000 do p2 := CtTyPtr(p2);
  Check('3001-deep pointer interned after rehash', p1 = p2);

  { nodes: children in order }
  n := CtNode(cnkCompound, 0);
  last := -1;
  for k := 1 to 3 do CtAddKid(n, CtNode(cnkBreak, k), last);
  Check('three kids', CtKidCount(n) = 3);
  Check('kid order', (CtNTok[CtNKid[n]] = 1) and (CtNTok[CtNNext[CtNNext[CtNKid[n]]]] = 3));
end.
