{ A comparer per specialization. }
{$mode objfpc} type generic TF<T> = function(const a, b: T): Integer; generic TC<T> = class F: specialize TF<T>; constructor Create(af: specialize TF<T>); end;
constructor TC.Create(af: specialize TF<T>); begin F := af; end;
type TA = class type TI = record V: Integer; end; TL = specialize TC<TI>; var L: TL; end;
var a: TA; begin a := TA.Create; a.L := TA.TL.Create(nil); WriteLn(a.L.F = nil); end.
