{$mode objfpc}{$H+}
type TRec = record s: array[1..2] of string; end; TDQ = array of TRec; TRe = record t: string; end; TDE = array of TRe;
function F4: TDQ; begin SetLength(Result, 2); Result[1].s[2] := Copy('f4x', 1, 2); end;
function F5: TDE; begin SetLength(Result, 2); Result[1].t := Copy('f5x', 1, 2); end;
var s: string;
begin WriteLn(F5[1].t); WriteLn(F5[1].t); s := F5[1].t; WriteLn(s); WriteLn(F4[1].s[2]); WriteLn(F4[1].s[2]); s := F4[1].s[2]; WriteLn(s); end.
