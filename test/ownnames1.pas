unit ownnames1;
{$mode objfpc}
interface
var V: Integer = 5; const Zed = 5; S = 'mine'; type TC = (cA, cB); TR = record a: Integer; end; procedure Go;
implementation
uses ownnames2;
procedure Go; var r: TR; begin r.a := 1; WriteLn(V, Zed, S, Ord(cB), SizeOf(TR), r.a); V := 6; WriteLn(ownnames2.V, ownnames2.Zed, ownnames2.S, Ord(ownnames2.cB)); end;
end.
