{ Outer variables and parameters. }
{$mode delphi} uses Classes; type TG<T> = class L: TList; function Count: Integer; end;
function TG<T>.Count: Integer;
  function Go(K: Integer): Integer; var C: Pointer; begin Result := 1; for C in L do Inc(Result); end;
begin L := TList.Create; L.Add(nil); Result := Go(3); end;
var g: TG<Integer>; begin g := TG<Integer>.Create; WriteLn(g.Count); g.Free; end.
