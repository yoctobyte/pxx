{ mode delphi }
{$mode delphi}
procedure O(q: Integer);
  function B(k: Integer; const s: string): string; forward;
  procedure Pr(x: Integer); forward;
  procedure A; begin Pr(2); WriteLn(B(2, 'x')); end;
  function B; begin if k = 0 then Result := s else Result := B(k - 1, s + Chr(65 + k + q)); end;
  procedure Pr; begin WriteLn(x + q); end;
begin A; Pr(q); end;
begin O(3); end.
