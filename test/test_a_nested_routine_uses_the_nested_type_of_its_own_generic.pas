{ TN of TG. }
{$mode objfpc} type generic TG<T> = class type TN = class N: TN; end; function Count: Integer; end;
function TG.Count: Integer; var x: TN;
  function Go(N: TN): Integer; begin Result := 1; if N <> nil then Inc(Result, Go(N.N)); end;
begin x := TN.Create; Result := Go(x); end;
type TGI = specialize TG<Integer>; TGS = specialize TG<string>; var g: TGI; s: TGS; begin g := TGI.Create; WriteLn(g.Count); g.Free; s := TGS.Create; WriteLn(s.Count); end.
