{ TRec(p^) and TRec(x) as arguments and in expressions. }
{$mode objfpc}{$H+}
type TV = record A, B: Integer; end; PV = ^TV; TL = record Data: Pointer; end; PL = ^TL; TA = array[0..1] of Integer; TS = string[5];
function Show(const v: TV): Integer; begin Result := v.A * 10 + v.B; end;
function ShowV(v: TV): Integer; begin Result := v.A * 10 + v.B; end;
procedure Ch(var v: TV); begin v.A := 7; end;
function Sa(const a: TA): Integer; begin Result := a[1]; end;
function Ss(const a: TS): Integer; begin Result := Length(a); end;
procedure U(var x; const y); begin WriteLn(Show(TV(x)), ShowV(TV(y)), Sa(TA(x))); Ch(TV(x)); end;
var v, w: TV; p: Pointer; l: PL; s: TS; d: Double;
begin v.A := 1; v.B := 2; p := @v; New(l); l^.Data := @v; s := 'abc';
  w := TV(p^); WriteLn(w.B); w := TV(l^.Data^); WriteLn(w.A, TV(l^.Data^).B); 
  WriteLn(ShowV(TV(p^)));
  WriteLn(Show(TV(p^)));
  WriteLn(Show(TV(l^.Data^))); Ch(TV(l^.Data^)); WriteLn(v.A); WriteLn(Sa(TA(l^.Data^))); l^.Data := @s; WriteLn(Ss(TS(l^.Data^)), TS(l^.Data^)); d := 2.5; p := @d; WriteLn(Double(p^):0:1, Trunc(Double(p^)), Integer(l^.Data^) and 255); U(v, v); WriteLn(v.A);
end.
