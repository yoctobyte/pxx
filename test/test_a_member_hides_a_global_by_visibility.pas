{ ...unless it is private in another unit; nested routines and class methods too. }
{$mode objfpc}{$H+}
uses uunit_member_vis;
type TW = class(TV) procedure T; class procedure S; class procedure Z; static; class var KV: Integer; class property KP: Integer read KV write KV; class function KM: Integer; end;
var FPr, FSt, FPt, FPu, PrM, PrCV, PvCV, KV, KP, KM, Loc, Nm: Integer;
class function TW.KM: Integer; begin Result := 90; end;
procedure TW.T; const Loc: Integer = 3; procedure N; begin WriteLn(FPt, ' ', KV, ' ', KP, ' ', Loc); KV := KV + 1; end; begin WriteLn(FPr, ' ', FSt, ' ', FPt, ' ', FPu, ' ', PrM, ' ', PrCV, ' ', PvCV, ' ', KV, ' ', KP, ' ', KM, ' ', Loc); N; end;
class procedure TW.S; begin WriteLn(KV, ' ', KP, ' ', KM, ' ', PrCV); KP := 61; end;
class procedure TW.Z; begin WriteLn(KV, ' ', KP, ' ', PrCV); end;
var w: TW;
begin FPr := 1; FSt := 2; FPt := 3; FPu := 4; PrM := 5; PrCV := 6; PvCV := 7; KV := 8; KP := 9; KM := 10; w := TW.Create; w.FPu := 44; TV.PrCV := 66; TW.KV := 88; w.T; w.S; TW.Z; WriteLn(KV, KP); end.
