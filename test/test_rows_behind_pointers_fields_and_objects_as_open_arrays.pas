{ The same row reached seven ways. }
{$mode objfpc}{$H+}
type TR = array[0..1] of Integer; TD = array of TR; PD = ^TD; TRec = record d: TD; end; PRec = ^TRec; TC = class d: TD; end; var d: TD; pp: PD; r: TRec; pr: PRec; c: TC; x: TR; dd: array of TD;
procedure P(var x: array of Integer); var i: Integer; begin for i := 0 to High(x) do Inc(x[i], 10); Write(Length(x), ' '); end; procedure Q(const x: array of Integer); var i: Integer; begin for i := 0 to High(x) do Write(x[i], ' '); WriteLn; end;
begin SetLength(d, 2); d[1][0] := 7; d[1][1] := 8; pp := @d; r.d := d; pr := @r; c := TC.Create; c.d := d; SetLength(dd, 1); dd[0] := d;
x := pp^[1]; Q(x); Q(d[1]); Q(r.d[1]); Q(pr^.d[1]); Q(c.d[1]); Q(dd[0][1]); Q(pp^[1]); P(d[1]); P(r.d[1]); P(pr^.d[1]); P(c.d[1]); P(dd[0][1]); P(pp^[1]); Q(d[1]); WriteLn(Length(pp^[1]), High(pr^.d[1]), pp^[1][1], SizeOf(pp^[1])); end.
