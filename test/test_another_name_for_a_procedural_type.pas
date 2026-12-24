{$mode objfpc}{$H+}
type
  TCmp = function(a, b: Pointer): Integer; TC2 = TCmp; TC3 = TC2; TC4 = type TCmp;
  TProc = procedure(const s: string; n: Integer = 5); TP2 = TProc;
  TEv = procedure(Sender: TObject; k: Integer) of object; TE2 = TEv;
  TStr = function: string; TS2 = TStr;
  TArrF = array[0..1] of TC2;
  TR = record c: TC2; e: TE2; end;
  TO1 = class f: TC2; ev: TE2; procedure H(Sender: TObject; k: Integer); property P: TC2 read f write f; property OnE: TE2 read ev write ev; end;
function Cmp(a, b: Pointer): Integer; begin Result := PtrInt(a) - PtrInt(b); end;
procedure Pr(const s: string; n: Integer); begin WriteLn(s, n); end;
function St: string; begin Result := 'st'; end;
procedure TO1.H(Sender: TObject; k: Integer); begin WriteLn('ev ', k, ' ', Sender = nil); end;
procedure Sort(Compare: TC2); begin if (1 > 0) and (Compare(Pointer(5), Pointer(3)) > 0) then WriteLn('gt'); end;
function Pick: TC2; begin Result := @Cmp; end;
var v: TC2; w: TC3; x: TC4; p: TP2; r: TR; o: TO1; a: TArrF; s: TS2; e: TE2; q: ^TC2;
begin
  Sort(@Cmp); v := @Cmp; w := v; x := TC4(v); WriteLn(v(Pointer(9), Pointer(4)), w(Pointer(9), nil), x(nil, nil));
  p := @Pr; p('x', 1); p('y'); r.c := v; WriteLn(r.c(Pointer(3), Pointer(1)));
  o := TO1.Create; o.f := v; o.ev := @o.H; o.ev(nil, 3); r.e := o.ev; r.e(o, 4); e := @o.H; e(nil, 6); o.OnE := e; o.OnE(nil, 8);
  WriteLn(o.f(Pointer(8), Pointer(2)), o.P(Pointer(7), Pointer(2)));
  a[1] := @Cmp; v := a[1]; WriteLn(v(Pointer(4), Pointer(1))); s := @St; WriteLn(s(), Length(s())); q := @v; w := q^; WriteLn(w(Pointer(2), Pointer(1)));
  WriteLn(Assigned(v), v = w, SizeOf(e), Pick()(Pointer(6), nil));
end.
