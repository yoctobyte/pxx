{ with o do N; with Mk do ClassName. }
{$mode delphi}
type TB = class F: Integer; class function N: string; virtual; function I: Integer; class procedure P; end; TX = class(TB) class function N: string; override; end; TR = record o: TX; end;
class function TB.N: string; begin Result := 'B' + ClassName; end; class function TX.N: string; begin Result := 'X' + ClassName; end; function TB.I: Integer; begin Result := 4; end; class procedure TB.P; begin WriteLn('P', ClassName); end;
function Mk: TB; begin Result := TX.Create; end;
var o: TB; r: TR; begin o := TX.Create; r.o := TX(o); with o do begin WriteLn(N, I); P; end; with o as TX do begin WriteLn(N, I); P; end; with TX(o) do begin WriteLn(N); P; end; with r.o do begin WriteLn(N); P; end; with Mk do begin WriteLn(N, ClassName); P; end; with TX.Create do begin WriteLn(N); P; Free; end; end.
