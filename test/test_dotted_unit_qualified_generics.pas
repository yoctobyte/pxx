program test_dotted_unit_qualified_generics;
{$mode delphi}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults;
type
  TL = Generics.Collections.TList<Integer>;
  TMy = class(Generics.Collections.TList<string>) procedure Two; end;
  TW = class F: Generics.Collections.TDictionary<string, Integer>; end;
procedure TMy.Two; begin Add('1'); Add('2'); end;
var l: TL; m: TMy; w: TW; x: Generics.Collections.TList<Double>; c: Classes.TList; s: Generics.Collections.TStack<Integer>; i: Integer;
begin
  l := TL.Create; l.Add(4); l.Add(5); Writeln(l.Count, l[1]); l.Free; m := TMy.Create; m.Two; Writeln(m.Count, m[1]); m.Free;
  w := TW.Create; w.F := Generics.Collections.TDictionary<string, Integer>.Create; w.F.Add('a', 3); Writeln(w.F['a']); w.F.Free; w.Free;
  x := Generics.Collections.TList<Double>.Create; x.Add(1.5); Writeln(x[0]:0:1); x.Free; c := Classes.TList.Create; c.Add(@i); Writeln(c.Count, c is Classes.TList); c.Free;
  s := Generics.Collections.TStack<Integer>.Create; s.Push(1); Writeln(s.Pop); s.Free;
end.
