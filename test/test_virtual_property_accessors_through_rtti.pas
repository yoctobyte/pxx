{ The accessor of the object, not that of the class that declares the property. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, Variants, TypInfo;
type
  TA = class(TPersistent) protected F: Integer; FS: string; function GetF: Integer; virtual; procedure SetF(v: Integer); virtual; function GetS: string; virtual; function GetI(i: Integer): Integer; virtual; function GetD: Double; virtual; abstract; procedure SetS(const v: string); virtual;
  published property P: Integer read GetF write SetF; property S: string read GetS write SetS; property Ix: Integer index 7 read GetI; property D: Double read GetD; end;
  TB = class(TA) protected function GetF: Integer; override; procedure SetF(v: Integer); override; function GetS: string; override; function GetI(i: Integer): Integer; override; function GetD: Double; override; end;
  TC = class(TB) protected function GetF: Integer; override; end;
function TA.GetF: Integer; begin Result := F; end; procedure TA.SetF(v: Integer); begin F := v; end; function TA.GetS: string; begin Result := 'a' + FS; end; procedure TA.SetS(const v: string); begin FS := v; end; function TA.GetI(i: Integer): Integer; begin Result := i; end;
function TB.GetF: Integer; begin Result := F * 10; end; procedure TB.SetF(v: Integer); begin F := v + 1; end; function TB.GetS: string; begin Result := 'b' + FS; end; function TB.GetI(i: Integer): Integer; begin Result := i * i; end; function TB.GetD: Double; begin Result := 1.5; end;
function TC.GetF: Integer; begin Result := inherited GetF + 1; end;
var o: TA; k: Integer;
begin for k := 0 to 1 do begin if k = 0 then o := TB.Create else o := TC.Create; SetOrdProp(o, 'P', 4); WriteLn(o.F, ' ', GetOrdProp(o, 'P'), ' ', o.P); SetStrProp(o, 'S', 'x'); WriteLn(GetStrProp(o, 'S'), GetOrdProp(o, 'Ix'), GetFloatProp(o, 'D'):0:1, GetPropValue(o, 'S')); o.Free; end; end.
