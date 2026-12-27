{ lists and dictionaries }
{$mode objfpc}{$H+}
uses Generics.Collections;
type TD = specialize TDictionary<Integer, string>;
procedure P;
type TIntegerList = specialize TList<Integer>;
var l: TIntegerList; i: Integer; d: TD;
begin l := TIntegerList.Create; d := TD.Create; d.Add(3, 'c'); d.Add(1, 'a'); for i in d.Keys do l.Add(i); l.Sort; for i := 0 to l.Count - 1 do Write(l[i]); WriteLn; l.Free; d.Free; end;
begin P; end.
