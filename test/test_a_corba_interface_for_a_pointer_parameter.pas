{ the pointer it is }
{$mode objfpc}{$interfaces corba}
uses Classes;
type IA = interface procedure Go; end; TX = class(TObject, IA) procedure Go; end; TL = class procedure Add(p: Pointer); end;
procedure TX.Go; begin end; procedure TL.Add(p: Pointer); begin WriteLn(p <> nil); end; procedure F(p: Pointer); begin WriteLn(p <> nil); end;
var i: IA; l: TFPList; t: TL;
begin i := TX.Create; F(i); t := TL.Create; t.Add(i); l := TFPList.Create; l.Add(i); WriteLn(l.Count, IA(l[0]) = i); end.
