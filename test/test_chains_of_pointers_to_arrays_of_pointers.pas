{ read, write, Inc, High, strings }
{$mode objfpc}{$H+}
type TI = array[0..3] of SmallInt; PI = ^TI; TPI = array[0..2] of PI; PTPI = ^TPI; TQ = array[0..1] of PTPI; PQ = ^TQ; TZ = array[0..1] of PQ; PZ = ^TZ;
 PPI = ^PI; TR = record q: PQ; f: array[0..1] of PTPI; z: PZ; end; PR = ^TR; PS = ^AnsiString; TPS = array[0..2] of PS; PTPS = ^TPS; TTPS = array[0..1] of PTPS; PTTPS = ^TTPS;
var i0, i1: TI; t: TPI; q: TQ; z: TZ; r: TR; p: PR; pzz: PZ; pp: PPI; s: AnsiString; ts: TPS; tts: TTPS; pts: PTTPS; k: Integer;
function GQ: PQ; begin GQ := @q; end;
begin for k := 0 to 3 do begin i0[k] := k + 1; i1[k] := -k - 1; end; t[0] := @i0; t[1] := @i1; t[2] := @i0; q[0] := @t; q[1] := @t; z[1] := @q; pzz := @z; r.q := @q; r.f[1] := @t; r.z := @z; p := @r;
 WriteLn(r.q^[1]^[1]^[2], ' ', p^.q^[0]^[2]^[3], ' ', p^.f[1]^[1]^[0], ' ', pzz^[1]^[0]^[1]^[3], ' ', p^.z^[1]^[1]^[0]^[1], ' ', GQ^[1]^[1]^[1]);
 Inc(pzz^[1]^[0]^[1]^[3], 10); WriteLn(i1[3]); p^.q^[0]^[0]^[1] := 77; WriteLn(i0[1], ' ', High(r.q^[1]^[1]^), ' ', SizeOf(r.q^[1]^[1]^), ' ', SizeOf(r.q^[1]^));
 i0 := pzz^[1]^[0]^[1]^; WriteLn(i0[0], i0[3]); pp := @t; WriteLn(pp^^[1], ' ', pp[1]^[1]); Inc(pp); WriteLn(pp^^[0]);
 s := 'abc'; ts[1] := @s; tts[0] := @ts; pts := @tts; WriteLn(pts^[0]^[1]^, Length(pts^[0]^[1]^), pts^[0]^[1]^[2]); pts^[0]^[1]^ := 'xyz' + pts^[0]^[1]^; WriteLn(s); end.
