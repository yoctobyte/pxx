{ R+ on p^, p[0], pp^^, F^, array fields and elements, and no false alarm on arrays indexed by a subrange. }
{$mode objfpc}{$H+}{$R+}
uses SysUtils;
type TI = 1..3; TS = string[5]; PI = ^Integer; TA = array[TI] of Integer; PTA = ^TA; TB = array[1..3] of TA; PTI = ^TI; PPTI = ^PTI; TG = PTI; TN = array[0..1] of PTI; TC = 'a'..'c'; PC = ^TC;
 TR = record A: array[TI] of Integer; B: array[1..2, 1..3] of Integer; C: TA; P: PI; Q: PTI; S: array[1..2] of string; T: array[1..2] of TS; D: array of Integer; E: array[TI] of TC; end;
var i: Integer; a: TA; b: TB; pa: PTA; r: TR; p: PI; q: PTI; pp: PPTI; g: TG; n: TN; d: array of Integer; pc1: PC; s: string; t: TI; ds: array of TI; ab: array[1..2] of TA;
function GP: PTI; begin GP := @t; end;
procedure Chk(k: Integer; v: Integer);
begin try case k of 0: q^ := v; 1: pp^^ := v; 2: g^ := v; 3: n[1]^ := v; 4: GP^ := v; 5: pc1^ := Chr(v); 6: r.E[2] := Chr(v); 7: ds[0] := v; 8: r.Q^ := v; 9: g[0] := v; end; Write('ok '); except on E: ERangeError do Write('range '); end; end;
begin
  i := 77; q := @t; pp := @q; g := @t; pc1 := @r.E[1]; n[1] := @t; r.Q := @t; SetLength(ds, 1);
  a[2] := i; b[1][2] := i; b[2] := a; pa := @a; pa^[3] := i; r.A[1] := i; r.B[1, 2] := i; r.B[2][3] := i; r.C[2] := i; r.C := a; r.A := r.A; p := @i; p^ := 1000; r.P := p; r.P^ := 2000; r.Q := q; SetLength(r.D, 2); r.D[1] := i; SetLength(d, 2); d[0] := i;
  r.S[1] := 'abcdef'; r.S[1][2] := 'z'; r.T[2] := 'uvwxy'; r.T[2][5] := '!'; s := r.S[1]; s[1] := 'Q'; ab[1] := a; ab[2][3] := 500; WriteLn(a[2], b[1][2], r.A[1], r.C[2], r.P^, r.S[1], r.T[2], s, ab[2][3]);
  for i := 0 to 9 do begin if i in [5, 6] then begin Chk(i, 98); Chk(i, 122); end else begin Chk(i, 2); Chk(i, 7); end; end; WriteLn(t);
end.
