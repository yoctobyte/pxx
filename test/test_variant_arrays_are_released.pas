{ 200000 arrays, the heap stays small. }
{$mode objfpc}{$H+}
uses SysUtils, Variants;
var i: Integer; v, w: Variant; s: string; h0: PtrUInt;
begin
  h0 := 0;
  for i := 1 to 200000 do begin v := VarArrayOf([i, 'abcdefghijklmnopqrstuvwxyz', VarArrayOf([1, 2])]); w := v; w[1] := 'zzzzzzzzzzzzzzzzzzzzzzzzzz'; s := v[1]; w := VarArrayCreate([0, 20], varInteger); w[3] := i; if i = 1000 then h0 := GetHeapStatus.TotalAllocated; end;
  WriteLn(s, ' ', w[3]); if h0 <> 0 then WriteLn(GetHeapStatus.TotalAllocated < h0 + 20000);
end.
