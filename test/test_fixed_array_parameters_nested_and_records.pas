{$mode objfpc}{$H+}
type TS = string[10]; TA = array[1..3] of TS; TR = record k: Byte; s: string; end; TRA = array[0..2] of TR; TM = array[0..1, 0..2] of LongInt; TV = array[0..2] of LongInt; TBig = array[0..9999] of LongInt; TCl = array[0..1] of TObject; TD = array[0..1] of Double;
var a: TA; r: TRA; m: TM; b: TBig; p: ^TA; c: TCl; d: TD; i: Integer;
procedure O1(const x: array of TS); var i: Integer; begin for i := 0 to High(x) do Write(x[i], ','); WriteLn; end;
procedure O1v(var x: array of TS); begin x[High(x)] := 'last'; end;
procedure O2(const x: array of TR); var i: Integer; begin for i := 0 to High(x) do Write(x[i].k, x[i].s, ','); WriteLn; end;
procedure O2v(var x: array of TR); begin x[1].s := x[1].s + '!'; end;
procedure O3(const x: array of TV); var i: Integer; begin for i := 0 to High(x) do Write(x[i][2], ','); WriteLn(High(x)); end;
procedure O4(var x: array of LongInt); begin Inc(x[High(x)]); WriteLn(High(x), ' ', x[High(x)]); end;
procedure O5(const x: array of TObject); begin WriteLn(High(x), ' ', x[0] = c[0]); end;
procedure O6(const x: array of Double); begin WriteLn(High(x), ' ', x[1]:0:2); end;
procedure P1(var x: TA); begin O1(x); O1v(x); WriteLn(a[3]); x[1] := 'one'; WriteLn(a[1]); end;
procedure P1c(const x: TA); begin O1(x); end;
procedure P1v(x: TA); begin O1v(x); O1(x); WriteLn(a[3]); end;
procedure P2(var x: TRA); begin O2(x); O2v(x); WriteLn(r[1].s); end;
procedure P2v(x: TRA); begin x[0].s := 'mine'; O2v(x); O2(x); WriteLn(r[0].s, r[1].s); end;
procedure P3(var x: TM); begin O4(x[1]); WriteLn(m[1][2], ' ', x[1, 2]); x[0, 2] := 8; WriteLn(m[0, 2]); end;
procedure P4(var x: TBig); begin O4(x); WriteLn(b[9999]); O4(x); end;
procedure P4c(const x: TBig); begin WriteLn(x[9999], ' ', High(x)); end;
procedure P5(const x: TCl; const y: TD); begin O5(x); O6(y); end;
procedure P6(x: TBig; y: TM); begin x[0] := 5; y[0, 0] := 9; O4(x); WriteLn(b[0], ' ', m[0, 0], ' ', b[9999]); end;
begin
  a[1] := 'aa'; a[2] := 'bb'; a[3] := 'cc'; for i := 0 to 2 do begin r[i].k := i; r[i].s := Chr(97 + i); end; for i := 0 to 2 do m[1][i] := i * 3;
  P1(a); P1c(a); P1v(a); New(p); p^ := a; P1c(p^); P1v(p^); P1(p^); P2(r); P2v(r); P3(m); P4(b); P4c(b); c[0] := TObject.Create; d[1] := 2.5; P5(c, d); P6(b, m);
end.
