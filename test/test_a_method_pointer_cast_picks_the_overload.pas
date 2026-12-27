{ TA(b) with b: TB }
{$mode objfpc}
type TA = procedure(a: Pointer) of object; TB = procedure(a: TObject) of object; TS = procedure(a: Pointer);
type TX = class procedure H(a: TObject); end; procedure TX.H(a: TObject); begin WriteLn('h'); end;
procedure P(x: TA); overload; begin WriteLn('A'); x(nil); end;
procedure P(x: TS); overload; begin WriteLn('S'); end;
procedure R(x: TA); begin x(nil); end;
var b: TB; a: TA; o: TX; begin o := TX.Create; b := @o.H; a := TA(b); P(a); R(TA(b)); P(TA(b)); o.Free; end.
