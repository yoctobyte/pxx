{ PropType^ is TypeInfo(T); a redeclared property is listed once. }
{$mode objfpc}{$H+}{$M+}
uses SysUtils, Classes, TypInfo;
type
  TC = (cRed, cBlue); TCs = set of TC; TSub = 1..9; TI2 = Integer; TS2 = type string; TStr8 = string[8];
  TArr = array of Integer; TEv = procedure(a: Integer) of object; TPr = function: Integer;
  TO2 = class(TPersistent) end;
  TX = class(TPersistent) private FI: Integer; FC: TC; FCs: TCs; FS: string; FSub: TSub; FI2: TI2; FS2: TS2; FT8: TStr8; FA: TArr; FE: TEv; FN: TNotifyEvent; FO: TO2; FD: Double; FSi: Single; FDt: TDateTime; F6: Int64; FB: Byte; FBo: Boolean; FCh: Char; FV: Variant; FW: WideString; FU: UnicodeString; FQ: QWord; FCu: Currency; FEx: Extended; FCd: Cardinal; FSm: SmallInt; FIn: IInterface;
  published property I: Integer read FI write FI; property C: TC read FC write FC; property Cs: TCs read FCs write FCs; property S: string read FS write FS; property Sub: TSub read FSub write FSub; property I2: TI2 read FI2; property S2: TS2 read FS2; property T8: TStr8 read FT8; property A: TArr read FA; property E: TEv read FE write FE; property N: TNotifyEvent read FN write FN; property O: TO2 read FO write FO; property D: Double read FD; property Si: Single read FSi; property Dt: TDateTime read FDt; property L6: Int64 read F6; property B: Byte read FB; property Bo: Boolean read FBo; property Ch: Char read FCh; property V: Variant read FV; property W: WideString read FW; property U: UnicodeString read FU; property Q: QWord read FQ; property Cd: Cardinal read FCd; property Sm: SmallInt read FSm; end;
  TY = class(TX) private FX: TX; published property I; property Z: TX read FX; end;
procedure P(const n: string; t: Pointer); var pi: PPropInfo; begin pi := GetPropInfo(TX, n); WriteLn(n, ' ', pi^.PropType^.Name, ' ', pi^.PropType^.Kind, ' ', Pointer(pi^.PropType) = t); end;
var l: PPropList; k, n: Integer; pi: PPropInfo;
begin
  P('I', TypeInfo(Integer)); P('C', TypeInfo(TC)); P('Cs', TypeInfo(TCs)); P('S', TypeInfo(string)); P('Sub', TypeInfo(TSub)); P('I2', TypeInfo(TI2)); P('S2', TypeInfo(TS2)); P('T8', TypeInfo(TStr8)); P('A', TypeInfo(TArr)); P('E', TypeInfo(TEv)); P('N', TypeInfo(TNotifyEvent)); P('O', TypeInfo(TO2)); P('D', TypeInfo(Double)); P('Si', TypeInfo(Single)); P('Dt', TypeInfo(TDateTime)); P('L6', TypeInfo(Int64)); P('B', TypeInfo(Byte)); P('Bo', TypeInfo(Boolean)); P('Ch', TypeInfo(Char)); P('V', TypeInfo(Variant)); P('U', TypeInfo(UnicodeString)); P('Q', TypeInfo(QWord)); P('Cd', TypeInfo(Cardinal)); P('Sm', TypeInfo(SmallInt));
  pi := GetPropInfo(TY, 'Z'); WriteLn(pi^.PropType^.Name); pi := GetPropInfo(TY, 'I'); WriteLn(pi^.PropType = TypeInfo(Integer)); n := GetPropList(TypeInfo(TY), l); k := 0; WriteLn(n); FreeMem(l);
end.
