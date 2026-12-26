{ TItem of TA and of TB. }
{$mode objfpc}
uses Generics.Collections;
type TA = class type TItem = record V: Integer; end; TL = specialize TList<TItem>; var L: TL; procedure Go; end;
procedure TA.Go; var i: TItem; begin L := TL.Create; i.V := 4; L.Add(i); WriteLn(L[0].V); L.Free; end;
var a: TA; begin a := TA.Create; a.Go; a.Free; end.
