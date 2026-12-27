{ time_low and its kin beside D1 to D4 }
{$mode objfpc}{$H+}
uses SysUtils;
const G: TGuid = '{D91C9AF4-3C93-420F-A303-BF5BA82BFD23}'; G2: TGuid = (D1: 1; D2: 2; D3: 3; D4: (1, 2, 3, 4, 5, 6, 7, 8));
var a: TGuid; i: Integer;
begin a := G; WriteLn(SizeOf(a), ' ', HexStr(a.time_low, 8), HexStr(a.time_mid, 4), HexStr(a.time_hi_and_version, 4), a.clock_seq_hi_and_reserved, ' ', a.clock_seq_low); for i := 0 to 5 do Write(a.node[i], ' '); a.time_low := 5; a.node[5] := 7; WriteLn(a.D1, ' ', a.D4[7], ' ', GuidToString(a), IsEqualGUID(a, G), GuidToString(G2)); end.
