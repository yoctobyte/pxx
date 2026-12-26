{ TPropInfo.Default, Index, PropProcs, IsStoredProp, and accessors with an index through RTTI. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, TypInfo;
type
  TKind = (kA, kB, kC); TKinds = set of TKind; TEv = procedure(x: Integer) of object;
  TBase = class(TPersistent)
  private FA, FB: Integer; FArr: array[0..3] of Integer; FS: array[0..3] of string; FK: TKind; FKs: TKinds; FKeep: Boolean; FO: array[0..1] of TObject; FD: array[0..1] of Double; FE: array[0..1] of TEv; FI: array[0..1] of Int64; FBy: array[0..1] of ShortInt;
    function GetI(i: Integer): Integer; procedure SetI(i, v: Integer); function GetS(i: Integer): string; procedure SetS(i: Integer; const v: string);
    function GetO(i: Integer): TObject; procedure SetO(i: Integer; v: TObject); function GetD(i: Integer): Double; procedure SetD(i: Integer; v: Double);
    function GetE(i: Integer): TEv; procedure SetE(i: Integer; v: TEv); function GetE0: TEv; procedure SetE0(v: TEv);
    function GetL(i: Integer): Int64; procedure SetL(i: Integer; v: Int64); function GetBy(i: Integer): ShortInt; procedure SetBy(i: Integer; v: ShortInt);
    function StA: Boolean; function StI(i: Integer): Boolean;
  protected function StV: Boolean; virtual;
  public procedure Hit(x: Integer); constructor Create; destructor Destroy; override;
  published
    property A: Integer read FA write FA stored StA default 7;
    property B: Integer read FB write FB stored FKeep nodefault;
    property C: Integer read FB write FB;
    property D: Integer read FB stored False default -3;
    property E: Integer read FB write FB stored StV default 1 + 2;
    property K: TKind read FK write FK default kB;
    property Ks: TKinds read FKs write FKs default [kA, kC];
    property Bo: Boolean read FKeep write FKeep default True;
    property S: string read FS[0] write FS[0];
    property I1: Integer index 1 read GetI write SetI default 5;
    property I2: Integer index 2 read GetI write SetI stored StI;
    property S1: string index 1 read GetS write SetS; property S3: string index 3 read GetS write SetS;
    property O1: TObject index 1 read GetO write SetO; property D1: Double index 1 read GetD write SetD;
    property E1: TEv index 1 read GetE write SetE; property E0: TEv read GetE0 write SetE0;
    property L1: Int64 index 1 read GetL write SetL; property By1: ShortInt index 1 read GetBy write SetBy;
  end;
  TSub = class(TBase) protected function StV: Boolean; override; published property A stored False default 9; property C default 11; property I1; property B; end;
function TBase.GetI(i: Integer): Integer; begin Result := FArr[i]; end; procedure TBase.SetI(i, v: Integer); begin FArr[i] := v; end;
function TBase.GetS(i: Integer): string; begin Result := FS[i] + '!'; end; procedure TBase.SetS(i: Integer; const v: string); begin FS[i] := v; end;
function TBase.GetO(i: Integer): TObject; begin Result := FO[i]; end; procedure TBase.SetO(i: Integer; v: TObject); begin FO[i] := v; end;
function TBase.GetD(i: Integer): Double; begin Result := FD[i]; end; procedure TBase.SetD(i: Integer; v: Double); begin FD[i] := v; end;
function TBase.GetE(i: Integer): TEv; begin Result := FE[i]; end; procedure TBase.SetE(i: Integer; v: TEv); begin FE[i] := v; end;
function TBase.GetE0: TEv; begin Result := FE[0]; end; procedure TBase.SetE0(v: TEv); begin FE[0] := v; end;
function TBase.GetL(i: Integer): Int64; begin Result := FI[i]; end; procedure TBase.SetL(i: Integer; v: Int64); begin FI[i] := v; end;
function TBase.GetBy(i: Integer): ShortInt; begin Result := FBy[i]; end; procedure TBase.SetBy(i: Integer; v: ShortInt); begin FBy[i] := v; end;
function TBase.StA: Boolean; begin Result := FA > 10; end; function TBase.StI(i: Integer): Boolean; begin Result := FArr[i] > i; end; function TBase.StV: Boolean; begin Result := False; end; function TSub.StV: Boolean; begin Result := True; end;
procedure TBase.Hit(x: Integer); begin WriteLn('hit', x, ClassName); end; constructor TBase.Create; begin inherited; FA := 7; end; destructor TBase.Destroy; begin inherited; end;
procedure Dump(o: TBase); var n, i: Integer; l: PPropList; p: PPropInfo; s: string; ls: TStringList;
begin ls := TStringList.Create; n := GetPropList(o, l); for i := 0 to n - 1 do begin p := l^[i]; WriteStr(s, p^.Name, ' def=', p^.Default, ' stored=', IsStoredProp(o, p), ' ix=', p^.Index, ' ixd=', (p^.PropProcs shr 6) and 1, ' st=', (p^.PropProcs shr 4) and 3 = ptConst); ls.Add(s); end; FreeMem(l); ls.Sort; Write(ls.Text); ls.Free; end;
var o: TBase; m: TMethod; e: TEv; k: Integer;
begin
  for k := 0 to 1 do begin if k = 0 then o := TBase.Create else o := TSub.Create;
    SetOrdProp(o, 'I1', 41); SetOrdProp(o, 'I2', 42); WriteLn(o.FArr[1], ' ', o.FArr[2], ' ', GetOrdProp(o, 'I1'), ' ', GetOrdProp(o, 'I2'));
    SetStrProp(o, 'S1', 'one'); SetStrProp(o, 'S3', 'three'); WriteLn(o.FS[1], o.FS[3], GetStrProp(o, 'S1'), GetStrProp(o, 'S3'));
    SetObjectProp(o, 'O1', o); WriteLn(o.FO[1] = o, GetObjectProp(o, 'O1') = o); SetFloatProp(o, 'D1', 2.5); WriteLn(o.FD[1]:0:2, ' ', GetFloatProp(o, 'D1'):0:2);
    SetInt64Prop(o, 'L1', 1234567890123); WriteLn(GetInt64Prop(o, 'L1')); SetOrdProp(o, 'By1', -5); WriteLn(GetOrdProp(o, 'By1'), ' ', o.FBy[1]);
    e := @o.Hit; m := TMethod(e); SetMethodProp(o, 'E1', m); SetMethodProp(o, 'E0', m); TEv(GetMethodProp(o, 'E1'))(1); TEv(GetMethodProp(o, 'E0'))(2); o.E1(3);
    WriteLn(IsStoredProp(o, 'A'), IsStoredProp(o, 'E'), IsStoredProp(o, 'I2')); o.FA := 11; o.FKeep := True; Dump(o); o.Free; end;
end.
