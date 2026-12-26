{ TList.Sort leaves equal items in the order fpc does. }
program ls1;
{$mode objfpc}
uses Classes, SysUtils;
function ByTens(a, b: Pointer): Integer;
begin
  Result := PtrInt(a) div 10 - PtrInt(b) div 10;
end;
function Never(a, b: Pointer): Integer;
begin
  Result := 0;
end;
var l: TList; n, i, seed, bad: Integer; h: LongWord;
begin
  seed := 7;
  for n := 0 to 40 do
  begin
    l := TList.Create;
    for i := 1 to n do
    begin
      seed := (seed * 1103 + 12345) mod 65521;
      l.Add(Pointer(PtrInt(seed mod 60)));
    end;
    if n mod 7 = 3 then l.Sort(@Never) else l.Sort(@ByTens);
    h := 0; bad := 0;
    for i := 0 to n - 1 do
    begin
      h := (h * 31 + LongWord(PtrUInt(l[i]))) and $FFFFFF;
      if (i > 0) and (n mod 7 <> 3) and (ByTens(l[i - 1], l[i]) > 0) then Inc(bad);
    end;
    Write(h, ':', bad, ' ');
    l.Free;
  end;
  WriteLn;
  l := TList.Create;
  for i := 1 to 20000 do l.Add(Pointer(PtrInt(i)));
  l.Sort(@ByTens);
  bad := 0;
  for i := 1 to l.Count - 1 do if ByTens(l[i - 1], l[i]) > 0 then Inc(bad);
  WriteLn(bad, ' ', PtrInt(l[5]), ' ', PtrInt(l[19999]));
  l.Free;
end.
