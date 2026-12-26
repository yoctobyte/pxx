{ In a list. }
{$mode objfpc} uses Generics.Collections; type generic TG<T> = class type TItem = record V: T; end; TL = specialize TList<TItem>; var L: TL; procedure Go; end;
procedure TG.Go; var I: TItem; begin L := TL.Create; L.Add(I); WriteLn(L.Count); L.Free; end; type TGI = specialize TG<Integer>; TGS = specialize TG<string>; var g: TGI; s: TGS; begin g := TGI.Create; g.Go; g.Free; s := TGS.Create; s.Go; end.
