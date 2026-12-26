{ Records, classes, pointers. }
{$mode objfpc} uses Generics.Collections; type generic TG<T> = class
 type TKind = (kA, kB); TInfo = class V: T; K: TKind; O: TInfo; Kids: array of TInfo; end; TL = specialize TObjectList<TInfo>; var L: TL; procedure Go; end; procedure TG.Go; begin L := TL.Create; WriteLn(L.Count); L.Free; end; type TGI = specialize TG<Integer>; var g: TGI; begin g := TGI.Create; g.Go; g.Free; end.
