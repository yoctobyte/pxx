{ Published properties of every kind read and written as variants. }
{$mode objfpc}{$H+}{$M+}
uses SysUtils, TypInfo, Variants;
type
  TColor = (cRed, cGreen, cBlue); TColors = set of TColor;
  TThing = class
  private
    FA: Integer; FS: string; FD: Double; FB: Boolean; FC: TColor; FCs: TColors; FQ: Int64; FU: QWord; FV: Variant; FW: Word; FCh: Char;
    function GetV2: Variant; procedure SetV2(const x: Variant); procedure SetS(const x: string);
  published
    property A: Integer read FA write FA; property S: string read FS write SetS; property D: Double read FD write FD; property B: Boolean read FB write FB;
    property C: TColor read FC write FC; property Cs: TColors read FCs write FCs; property Q: Int64 read FQ write FQ; property U: QWord read FU write FU;
    property V: Variant read FV write FV; property V2: Variant read GetV2 write SetV2; property W: Word read FW write FW; property Ch: Char read FCh write FCh;
  end;
function TThing.GetV2: Variant; begin Result := FV; end;
procedure TThing.SetV2(const x: Variant); begin FV := x; end;
procedure TThing.SetS(const x: string); begin FS := '<' + x + '>'; end;
var t: TThing; n: string; v: Variant; i: Integer; names: array[0..11] of string = ('A','S','D','B','C','Cs','Q','U','V','V2','W','Ch');
begin
  t := TThing.Create;
  SetPropValue(t, 'A', 5); SetPropValue(t, 'S', 'str'); SetPropValue(t, 'D', 2.5); SetPropValue(t, 'B', True); SetPropValue(t, 'C', 'cBlue'); SetPropValue(t, 'Cs', 'cRed,cBlue');
  SetPropValue(t, 'Q', Int64(1) shl 40); SetPropValue(t, 'U', 9); SetPropValue(t, 'V', 'vv'); SetPropValue(t, 'W', 65535); SetPropValue(t, 'Ch', 65);
  for i := 0 to 11 do begin v := GetPropValue(t, names[i]); WriteLn(names[i], '=', VarToStr(v)); end;
  WriteLn(VarToStr(GetPropValue(t, 'C', False)), VarToStr(GetPropValue(t, 'Cs', False)));
  SetPropValue(t, 'C', 1); SetPropValue(t, 'Cs', 2); SetPropValue(t, 'V2', 7); SetPropValue(t, 'S', 12); SetPropValue(t, 'A', '33'); SetPropValue(t, 'D', 4); SetPropValue(t, 'B', 0);
  WriteLn(Ord(t.C), cGreen in t.Cs, cRed in t.Cs, Integer(t.V), t.S, t.A, t.D:0:1, t.B);
  WriteLn(VarToStr(GetVariantProp(t, 'V')), VarToStr(GetPropValue(t, GetPropInfo(t, 'A')))); SetVariantProp(t, 'V', 'zz'); n := t.V2; WriteLn(n);
  t.Free;
end.
