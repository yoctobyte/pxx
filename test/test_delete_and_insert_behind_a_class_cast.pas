{ Delete and Insert on a field of a cast; Format index without digits }
{$mode objfpc}{$H+}{$modeswitch arrayoperators}
uses SysUtils;
type TA = class end; TB = class(TA) L: array of TObject; S: array of string; end; TR = record P: Pointer; end;
var a: TA; r: TR; i: Integer; s: string;
begin a := TB.Create; r.P := Pointer(a); SetLength(TB(a).S, 4); for i := 0 to 3 do TB(a).S[i] := 's' + IntToStr(i); Delete(TB(a).S, 1, 1); Insert('n', TB(a).S, 0); Delete(TB(r.P).S, 2, 1); Delete((a as TB).S, 0, 1); for s in TB(a).S do Write(s, ' '); WriteLn(Length(TB(a).S)); WriteLn(Format('%d %d %:3d %d', [7, 8])); end.
