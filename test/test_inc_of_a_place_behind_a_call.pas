{ Inc, Include, Insert, SetLength, Str and Val on GC.F. }
{$mode objfpc}{$H+}
type TR = record A: Integer; B: array[0..2] of Byte; end; PR = ^TR; TC = class F: Integer; R: TR; S: string; St: set of Byte; function Me: TC; end; var c: TC; n: Integer; g: TR;
function TC.Me: TC; begin Inc(n); Me := Self; end; function GC: TC; begin Inc(n); GC := c; end; function GP: PR; begin Inc(n); GP := @g; end; function GI(k: Integer): PInteger; begin Inc(n); GI := @g.A; end;
begin c := TC.Create; Inc(GC.F); Inc(GC.Me.F, 2); Dec(GC.R.B[1]); Inc(GP^.A, 4); Inc(GI(1)^); Inc(c.Me.R.A); Inc(GC().F); Include(GC.St, 3); Exclude(GC.St, 4); Insert('ab', GC.S, 1); Delete(GC.S, 1, 1); SetLength(GC.S, 1); WriteLn(c.F, ' ', c.R.B[1], ' ', g.A, ' ', c.R.A, ' ', 3 in c.St, c.S, n); Str(5, GC.S); Val('12', GC.F, GP^.A); WriteLn(c.S, c.F, g.A); FillChar(GC.R, 4, 1); Move(GC.R, GP^, 4); WriteLn(g.A = c.R.A, n); end.
