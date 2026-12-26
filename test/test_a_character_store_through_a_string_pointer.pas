{ ps^[1] := c copies a shared string first. }
{$mode objfpc}{$H+}
type PStr = ^string; PPStr = ^PStr; TR = record S: string; P: PStr; end; PR = ^TR; TC = class F: string; P: PStr; end;
var ps: PStr; s, u: string; pa: array[0..1] of PStr; r: TR; qr: PR; pps: PPStr; c: TC; i: Integer; d: array of PStr;
procedure SetC(var x: Char); begin x := '#'; end; function GP: PStr; begin GP := @s; end; procedure Fill(p: PStr; k: Char); var i: Integer; begin for i := 1 to Length(p^) do p^[i] := k; end;
begin New(ps); ps^ := 'str'; ps^[1] := 'S'; WriteLn(ps^); u := ps^; ps^[2] := 'T'; WriteLn(ps^, u); s := 'lit'; ps := @s; u := s; ps^[1] := 'L'; WriteLn(s, u); pa[1] := @s; u := s; pa[1]^[2] := 'I'; WriteLn(s, u); u := s; Inc(ps^[3]); WriteLn(s, u); u := s; SetC(ps^[1]); WriteLn(s, u);
s := 'abc'; u := s; r.P := @s; r.P^[1] := '1'; qr := @r; qr^.P^[2] := '2'; pps := @ps; ps := @s; pps^^[3] := '3'; WriteLn(s, u); c := TC.Create; c.P := @c.F; c.F := 'field'; u := c.F; c.P^[1] := 'F'; WriteLn(c.F, u); GP^[1] := 'g'; WriteLn(s); SetLength(d, 1); d[0] := @u; d[0]^[5] := 'D'; WriteLn(u, c.F); s := 'const'; u := s; Fill(@s, 'z'); WriteLn(s, u); for i := 1 to 3 do Write(ps^[i], PStr(@u)^[i]); WriteLn; PStr(@u)^[1] := 'K'; WriteLn(u); u := s; Move('ab', ps^[1], 2); WriteLn(s, u); UniqueString(ps^); WriteLn(ps^[Length(ps^)]); end.
