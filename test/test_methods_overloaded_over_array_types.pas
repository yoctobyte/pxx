{ ...of methods, virtual and overridden, constructors, interface methods and forward routines. }
{$mode objfpc}{$H+}
type T3 = array[1..3, 1..3] of Integer; TVec = array[1..3] of Integer; T2 = array[1..2] of Integer; TD = array of Integer; TDD = array of TD;
TBase = class
  procedure P(const a: T3); overload; virtual;
  procedure P(const a: TVec); overload; virtual;
  procedure P(const a: TD); overload; virtual;
  procedure P(const a: TDD); overload; virtual;
  class function S(const a: T2): string; overload;
  class function S(const a: TVec): string; overload;
  constructor Create(const a: TVec); overload;
  constructor Create(const a: T3); overload;
end;
TKid = class(TBase)
  procedure P(const a: TVec); override;
  procedure P(const a: TDD); override;
end;
IFoo = interface procedure Q(const a: TVec); procedure Q(const a: T3); end;
TFoo = class(TInterfacedObject, IFoo) procedure Q(const a: T3); procedure Q(const a: TVec); end;
TRec = record x: Integer; end;
procedure TBase.P(const a: T3); begin WriteLn('base T3 ', a[2, 2]); end;
procedure TBase.P(const a: TVec); begin WriteLn('base TVec ', a[2]); end;
procedure TBase.P(const a: TD); begin WriteLn('base TD ', Length(a)); end;
procedure TBase.P(const a: TDD); begin WriteLn('base TDD ', Length(a)); end;
class function TBase.S(const a: T2): string; begin Result := 'T2'; end;
class function TBase.S(const a: TVec): string; begin Result := 'TVec'; end;
constructor TBase.Create(const a: TVec); begin WriteLn('create TVec ', a[3]); end;
constructor TBase.Create(const a: T3); begin WriteLn('create T3 ', a[3, 3]); end;
procedure TKid.P(const a: TVec); begin WriteLn('kid TVec ', a[1]); inherited P(a); end;
procedure TKid.P(const a: TDD); begin WriteLn('kid TDD ', Length(a)); end;
procedure TFoo.Q(const a: T3); begin WriteLn('foo T3 ', a[1, 2]); end;
procedure TFoo.Q(const a: TVec); begin WriteLn('foo TVec ', a[1]); end;
procedure F(a: T3); forward; overload;
procedure F(a: TVec); forward; overload;
procedure F(a: TVec); begin a[1] := 0; WriteLn('F TVec ', a[1], a[2]); end;
procedure F(a: T3); begin a[1, 1] := 0; WriteLn('F T3 ', a[1, 1], a[2, 2]); end;
procedure O(const a: array of Integer); begin WriteLn('open ', Length(a)); end;
var a: T3; v: TVec; b: T2; d: TD; dd: TDD; i, j: Integer; k: TBase; f1: IFoo;
procedure Loc(const q: TVec; var w: T3); begin F(q); F(w); F(w[2]); k.P(q); k.P(w); O(q); O(w[1]); end;
begin for i := 1 to 3 do begin v[i] := i * 10; for j := 1 to 3 do a[i, j] := i * j; end; b[1] := 1; b[2] := 2;
SetLength(d, 4); SetLength(dd, 2);
k := TBase.Create(v); k.P(a); k.P(v); k.P(d); k.P(dd); k.Free;
k := TKid.Create(a); k.P(a); k.P(v); k.P(d); k.P(dd); k.P(dd[1]); k.P(a[3]);
WriteLn(TBase.S(b), ' ', TBase.S(v), ' ', TBase.S(a[1]));
f1 := TFoo.Create; f1.Q(a); f1.Q(v); f1.Q(a[2]);
F(a); F(v); F(a[1]);
O(b); O(v); O(d); O([1, 2]); Loc(v, a); k.Free; end.
