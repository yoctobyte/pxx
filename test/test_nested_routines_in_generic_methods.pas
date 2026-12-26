{ The method ended at the nested routine. }
{$mode objfpc} type generic TG<T> = class V: T; function Count: Integer; end;
function TG.Count: Integer;
  function Go(N: Integer): Integer; begin Result := 1; if N > 0 then Inc(Result, Go(N - 1)); end;
begin Result := Go(3); end;
type TGI = specialize TG<Integer>; var g: TGI; begin g := TGI.Create; WriteLn(g.Count); g.Free; end.
