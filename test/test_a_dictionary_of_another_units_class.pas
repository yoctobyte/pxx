{ TDictionary<string, TStringList> and friends. }
{$mode delphi}
uses Classes, Generics.Collections;
var d: TDictionary<string, TStringList>; l: TList<TStringList>; s: TStringList;
begin d := TDictionary<string, TStringList>.Create; s := TStringList.Create; d.Add('a', s); s.Add('x'); WriteLn(d['a'].Count, d.TryGetValue('b', s)); l := TList<TStringList>.Create; WriteLn(l.Count); end.
