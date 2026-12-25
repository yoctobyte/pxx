{ (o as TX).N, TX(o).N, (o).N: Self is the runtime class. }
{$mode delphi}
type TX = class class function N: string; procedure P; end; TA = array[0..1] of TX; TR = record F: TX; end;
class function TX.N: string; begin Result := 'X' + ClassName; end;
function Mk: TX; begin Result := TX.Create; end;
procedure TX.P; begin WriteLn(N, Self.N, TX(Self).N); end;
var o: TX; a: TA; r: TR; p: ^TX; begin o := TX.Create; a[1] := o; r.F := o; p := @o; WriteLn(o.N, a[1].N, r.F.N, p^.N, Mk.N, (o).N); o.P; WriteLn(TX(o).N); WriteLn((o as TX).N); end.
