{ fields and rows too }
{$mode objfpc}
type PS = ^AnsiString; TC = class end; PC = ^TC; TE = (x, y, z); PTE = ^TE; PR = ^TR; TR = record a: Integer; end;
procedure S(p: PS); begin WriteLn(p[1]); end; procedure E(p: PTE); begin WriteLn(p[1]); end; procedure K(p: PC); begin WriteLn(p[1] = nil); end;
procedure Rr(const p: PR); begin WriteLn(p[1].a); end;
type TF = record m: array[0..2] of TR; end;
var a: array[0..1] of AnsiString; b: array[0..2] of TE = (x, y, z); c: array[0..1] of TC; f: TF; pf: ^TF; n: array[0..1, 0..2] of TR;
begin a[1] := 'one'; S(a); E(b); K(c); f.m[1].a := 5; Rr(f.m); pf := @f; Rr(pf^.m); n[1][1].a := 8; Rr(n[1]); end.
