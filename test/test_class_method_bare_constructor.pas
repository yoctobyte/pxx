{$mode objfpc}{$H+}
type TS = class class var Inst: TS; n: LongInt; class function Get: TS; class function Two: LongInt; function Same: TS; end; TT = class(TS) end;
class function TS.Get: TS; begin if Inst = nil then begin Inst := Create; Inst.n := 5; end; Result := Inst; end;
class function TS.Two: LongInt; var a: TS; begin a := Self.Create; a.n := 3; Result := a.n + Create.n; with Create do begin n := 4; Inc(Result, n); Free; end; a.Free; end;
function TS.Same: TS; begin Result := TS.Create; end;
begin WriteLn(TT.Get.ClassName, TS.Get.n, TS.Get = TT.Get, TS.Two, TS.Get.Same.ClassName); end.
