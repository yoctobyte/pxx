{ Pointer(-1) }
{$mode objfpc}
type PR = ^TR; TR = record a: Integer; end;
const P1 = Pointer(-1); P2 = PR(8); P3 = PChar(nil);
var p: Pointer; r: PR;
begin p := P1; r := P2; WriteLn(p = P1, PtrInt(p), ' ', PtrInt(r), P3 = nil, P2 = r); end.
