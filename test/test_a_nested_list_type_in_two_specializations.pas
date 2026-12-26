{ Each has its own record. }
{$mode objfpc} uses Generics.Collections; type generic TG<T> = class
 type TItem = record V: T; end; TL = specialize TList<TItem>; var L: TL; procedure Go; end; procedure TG.Go; begin L := TL.Create; WriteLn(L.Count); L.Free; end; type TGI = specialize TG<Integer>; var g: TGI; begin g := TGI.Create; g.Go; g.Free; end.
