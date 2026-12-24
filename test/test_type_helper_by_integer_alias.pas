{$mode objfpc}{$H+}{$modeswitch typehelpers}
type TIH = type helper for Integer function T: Integer; end; TCH = type helper for Cardinal function T: Integer; end; TQH = type helper for Int64 function T: Integer; end; TNH = type helper for QWord function T: Integer; end;
function TIH.T: Integer; begin Result := 1; end; function TCH.T: Integer; begin Result := 2; end; function TQH.T: Integer; begin Result := 3; end; function TNH.T: Integer; begin Result := 4; end;
var a: LongInt; b: DWord; c: LongWord; d: SizeInt; e: NativeInt; f: SizeUInt; g: NativeUInt; h: PtrInt; q: Integer; k: PtrUInt;
begin WriteLn(a.T, b.T, c.T, d.T, f.T, h.T, q.T, k.T); end.
