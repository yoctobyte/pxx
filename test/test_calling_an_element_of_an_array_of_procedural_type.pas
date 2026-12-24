{ Calling an element of an array of a procedural type, and through a pointer to
  one: named and inline arrays, constants, fields, parameters, results. }
{$mode objfpc}{$H+}
type
  TCmp = function(a, b: Integer): Integer;
  TP = procedure(n: Integer);
  TE = procedure(n: Integer) of object;
  TF = function: Integer;
  TEn = (x, y);
  TA2 = array[0..1] of TCmp;
  TD = array of TP;
  TEv = array[1..2] of TE;
  TNd = array[0..1] of TA2;
  TDD = array of TD;
  TTab = array[TEn] of TP;
  PC = ^TCmp;
  PE = ^TE;
  PA = ^TA2;
  TR = record n: string; p: TP; a: TA2; d: array of TP; c: PC; end;
  TO1 = class
    f: array[0..1] of TP;
    procedure H(n: Integer);
    procedure Run;
  end;

function Cmp(a, b: Integer): Integer; begin Result := a - b; end;
procedure P(n: Integer); begin WriteLn('P', n); end;
function G: Integer; begin Result := 9; end;
procedure TO1.H(n: Integer); begin WriteLn('H', n); end;
procedure TO1.Run; begin f[0] := @P; f[0](3); Self.f[0](4); end;

const
  Tab: TTab = (@P, @P);
  Inl: array[0..1] of TF = (@G, @G);
  Recs: array[0..1] of record n: string; p: TP; end = ((n: 'a'; p: @P), (n: 'b'; p: @P));

procedure ByConst(const a: TA2); begin WriteLn(a[1](5, 3)); end;
procedure ByVar(var a: TD); begin a[0](5); end;
procedure Open(const a: array of TP); var i: Integer; begin for i := 0 to High(a) do a[i](i); end;
function MkD: TD; begin SetLength(Result, 1); Result[0] := @P; Result[0](1); end;
function MkA: TA2; begin Result[0] := @Cmp; Result[1] := @Cmp; end;
function MkP: PC; begin New(Result); Result^ := @Cmp; end;

var
  a: TA2; d: TD; ev: TEv; nd: TNd; dd: TDD; q: PC; qe: PE; qa: PA; ip: ^TP; e: TEn;
  r: TR; o: TO1; v: TCmp; m: TE; i: Integer;
begin
  a[1] := @Cmp; WriteLn(a[1](5, 3)); ByConst(a);
  SetLength(d, 1); d[0] := @P; d[0](2); ByVar(d); Open([@P, @P]);
  o := TO1.Create; ev[2] := @o.H; ev[2](7); o.Run; o.f[0](5);
  nd[1, 0] := @Cmp; WriteLn(nd[1, 0](5, 3), nd[1][0](5, 1));
  SetLength(dd, 2, 2); dd[1, 0] := @P; dd[1, 0](8); dd[1][0](9);
  v := @Cmp; q := @v; WriteLn(q^(6, 3)); m := @o.H; qe := @m; qe^(10);
  qa := @a; WriteLn(qa^[1](9, 3)); ip := @d[0]; ip^(11);
  for e := x to y do Tab[e](Ord(e));
  WriteLn(Inl[1]() + 1); for i := 0 to 1 do begin Write(Recs[i].n); Recs[i].p(i); end;
  r.a[1] := @Cmp; SetLength(r.d, 1); r.d[0] := @P; r.c := q; WriteLn(r.a[1](5, 1), r.c^(5, 4)); r.d[0](12);
  MkD()[0](2); WriteLn(MkA()[1](7, 2)); WriteLn(MkP()^(5, 3));
  if Assigned(ev[2]) and not Assigned(ev[1]) then ev[2](13);
end.
