{ PBA(@x)^ with MaxInt div SizeOf elements }
{$mode objfpc}{$H+}
type TB = array[0..3] of SmallInt; TN = 0..(MaxInt div SizeOf(TB)) - 1; TRow = array[TN] of TB; PRow = ^TRow; T2 = 0..(MaxInt div SizeOf(PRow)) - 1; TBA = array[T2] of PRow; PBA = ^TBA;
 PC = ^TC; TF = function(c: PC; const a: array of PRow): Boolean; TG = procedure(c: PC; var a: array of PRow); TE = record enc: TF; dec: TG; end; TC = record e: ^TE; buf: array[0..2] of PRow; end;
 PS = ^TS; TS = record v: array[0..3] of Integer; end; TST = record cur: TS; p: Pointer; end;
var d: array[0..9] of TB; c: TC; e: TE; k: Integer;
function One(var st: TST; const b: TB; last: Integer; t: PS): Boolean; begin WriteLn(b[0] - last, ' ', b[2]); One := True; end;
function M(c: PC; const a: array of PRow): Boolean; var st: TST; i: Integer; begin st.cur.v[0] := 1; for i := 0 to 1 do begin if not One(st, a[i]^[0], st.cur.v[0], @st.cur) then Exit(False); st.cur.v[0] := a[i]^[0][0]; end; M := True; end;
procedure G(c: PC; var a: array of PRow); begin a[1] := @d[1]; WriteLn(a[1]^[0][0]); end;
begin for k := 0 to 3 do begin d[0][k] := k + 1; d[1][k] := -k - 1; end; c.e := @e; e.enc := @M; e.dec := @G; for k := 0 to 2 do c.buf[k] := @d;
 WriteLn(c.e^.enc(@c, PBA(@c.buf)^)); if not (c.e^.enc(@c, c.buf)) then WriteLn('no'); c.e^.dec(@c, PBA(@c.buf)^); WriteLn(c.buf[1]^[0][3]); c.buf[1] := @d; c.e^.dec(@c, c.buf); WriteLn(c.buf[1]^[0][3]); M(@c, PBA(@c.buf)^); end.
