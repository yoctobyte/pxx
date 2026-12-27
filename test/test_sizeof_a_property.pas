{ records and simple types }
{$mode objfpc}{$H+}
type TH = packed record a: Integer; b: Byte; end; TC = class F: TH; FS: Word; property H: TH read F; property S: Word read FS; procedure P; end;
procedure TC.P; begin WriteLn(SizeOf(H), SizeOf(S), SizeOf(F), SizeOf(Self.S)); end;
var c: TC; begin c := TC.Create; c.P; WriteLn(SizeOf(c.H), ' ', SizeOf(c.S)); end.
