{$mode objfpc}{$H+}
type TA = array[2..5] of LongInt; TS = array[0..1] of string; TC = array[0..7] of Char; TR = record a: TA; s: TS; end;
  C1 = class f: TA; procedure M(var x: TA); virtual; procedure N(const x: TA; var y: TS); function G(out x: TA): LongInt; end;
  TPr = procedure(var x: TA); TPm = procedure(var x: TA) of object;
var a: TA; s: TS; r: TR; o: C1; c: TC; pr: TPr; pm: TPm;
function Sum(const x: array of LongInt): LongInt; var i: Integer; begin Sum := 0; for i := 0 to High(x) do Sum := Sum + x[i]; end;
procedure Bump(var x: array of LongInt); var i: Integer; begin for i := 0 to High(x) do Inc(x[i]); end;
procedure Js(const x: array of string); var i: Integer; begin for i := Low(x) to High(x) do Write(x[i], ';'); WriteLn(Length(x)); end;
procedure F1(var x: TA); begin WriteLn(Sum(x), ' ', Low(x), ' ', High(x), ' ', Length(x), ' ', SizeOf(x)); Bump(x); WriteLn(x[2], ' ', a[2]); end;
procedure F2(const x: TA); begin WriteLn(Sum(x), ' ', x[High(x)]); end;
procedure F3(x: TA); begin x[2] := 1000; WriteLn(Sum(x), ' ', a[2]); end;
procedure F4(var x: TS); begin Js(x); x[0] := x[0] + 'k'; WriteLn(s[0]); end;
procedure F5(const x: TS); begin Js(x); end;
procedure F6(x: TS); begin x[0] := 'own'; Js(x); WriteLn(s[0]); end;
procedure F7(var x: TC); begin x[0] := 'Z'; WriteLn(c, ' ', x); end;
procedure F8(const x: TC); begin WriteLn(x); end;
procedure FF(var x: TA); forward;
procedure G1(x: TA); procedure In1; begin x[3] := 77; end; begin In1; F1(x); F2(x); WriteLn(x[3]); end;
procedure FF(var x: TA); procedure In2; begin x[3] := 78; end; begin In2; WriteLn(a[3], ' ', x[3]); end;
procedure C1.M(var x: TA); begin x[4] := 44; WriteLn(f[4], ' ', x[4]); end;
procedure C1.N(const x: TA; var y: TS); begin f[2] := 5; WriteLn(x[2]); y[1] := 'n'; WriteLn(s[1]); end;
function C1.G(out x: TA): LongInt; begin x[5] := 6; G := f[5] + x[5]; end;
begin
  a[2] := 1; a[3] := 2; a[4] := 3; a[5] := 4; F1(a); F2(a); F3(a); s[0] := 'ab'; s[1] := 'cd'; F4(s); F5(s); F6(s);
  c := 'abcdefgh'; F7(c); F8(c); G1(a); FF(a); r.a := a; r.s := s; F1(r.a); F4(r.s); F6(r.s);
  o := C1.Create; o.f := a; o.M(o.f); o.N(o.f, s); WriteLn(o.G(o.f)); pr := @F1; pr(a); pr(r.a); pm := @o.M; pm(a); pm(o.f); F2(o.f);
end.
