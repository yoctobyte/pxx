program test_generic_routine_local_type_args;
{ A type declared inside a routine as the argument of a generic routine: each
  routine's own type, with the types it is made of; nested routines, methods,
  aliases, two generic routines over one type, the same name everywhere. }
{$mode objfpc}{$H+}
type
  TGlob = record a, b: Word; end;
  TCls = class
    procedure M;
    class procedure CM;
  end;
generic function Sz<T>(const a: T): Integer;
begin Result := SizeOf(a); end;
generic procedure Swp<T>(var a, b: T);
var h: T;
begin h := a; a := b; b := h; end;
generic function Get<T, U>(const a: T; b: U): Int64;
begin Result := a.v + b; end;
procedure A1;
type TT = record a, b, c: Byte; end;
var t: TT;
begin WriteLn(specialize Sz<TT>(t)); end;
procedure A2(n: Integer);
type
  TIn = record x, y: Integer; end;
  TT = record v: Int64; i: TIn; g: TGlob; end;
  PT = ^TT;
  TA = array[0..2] of TT;
  TI = Integer;
var t, u: TT; p, q: PT; a: TA;
  function Inner(k: Integer): Integer;
  type TT = packed record v: Byte; end;
  var z: TT;
  begin z.v := k; Inner := specialize Sz<TT>(z) + specialize Get<TT, TI>(z, 1); end;
begin
  t.v := 5; t.i.y := 7; u.v := 6; u.i.y := n;
  specialize Swp<TT>(t, u);
  WriteLn(t.v, ' ', t.i.y, ' ', u.i.y, ' ', specialize Sz<TT>(t));
  p := @t; q := @u; specialize Swp<PT>(p, q); WriteLn(p^.v, ' ', q^.v, ' ', specialize Sz<TA>(a));
  WriteLn(Inner(40), ' ', specialize Get<TT, TI>(t, 100), ' ', specialize Sz<TI>(n));
end;
procedure TCls.M;
type TT = array[0..4] of Char;
var x: TT;
begin x := 'abcde'; WriteLn(specialize Sz<TT>(x)); end;
class procedure TCls.CM;
type TT = string[7];
var x, y: TT;
begin x := 'one'; y := 'two'; specialize Swp<TT>(x, y); WriteLn(x, y, specialize Sz<TT>(x)); end;
procedure A3;
var g, h: TGlob;
begin g.a := 1; h.a := 2; specialize Swp<TGlob>(g, h); WriteLn(g.a, h.a, specialize Sz<TGlob>(g)); end;
var c: TCls;
begin A1; A2(9); c := TCls.Create; c.M; TCls.CM; A3; c.Free; end.
