{ Per specialization. }
{$mode objfpc} type generic TC<T> = class V: T; procedure Add(const x: T); end; procedure TC.Add(const x: T); begin V := x; WriteLn(SizeOf(V)); end;
type TA = class type TItem = record V: Integer; end; TL = specialize TC<TItem>; var L: TL; procedure Go; end;
TB = class type TItem = record V, W: Integer; end; TL = specialize TC<TItem>; var L: TL; procedure Go; end;
procedure TA.Go; var I: TItem; begin L := TL.Create; L.Add(I); L.Free; end;
procedure TB.Go; var I: TItem; begin L := TL.Create; L.Add(I); L.Free; end;
begin TA.Create.Go; TB.Create.Go; end.
