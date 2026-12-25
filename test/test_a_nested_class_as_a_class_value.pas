{ m.ClassType = TH.TLI. }
{$mode delphi}
uses Generics.Collections;
type TH = class type TLI = TList<Integer>; class function Mk: TLI; static; end;
class function TH.Mk: TLI; begin Result := TLI.Create; Result.Add(4); end;
var m: TList<Integer>; begin m := TH.Mk; WriteLn(m.Count, m is TList<Integer>, m.ClassType = TH.TLI); m.Free; end.
