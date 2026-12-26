{ TN of TA and of TB. }
{$mode objfpc} type TA = class type TN = class N: TN; end; function Count: Integer; end; TB = class type TN = class N: TN; V: array[0..9] of Integer; end; function Count: Integer; end;
function TA.Count: Integer;
  function Go(N: TN): Integer; begin Result := 1; if N <> nil then Inc(Result, Go(N.N)); end;
begin Result := Go(TN.Create); end;
function TB.Count: Integer;
  function Go(N: TN): Integer; begin Result := N.InstanceSize; if N.N <> nil then Inc(Result, Go(N.N)); end;
begin Result := Go(TN.Create); end;
begin WriteLn(TA.Create.Count, ' ', TB.Create.Count); end.
