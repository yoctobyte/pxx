{ Mode delphi: Locate with VarArrayOf, FieldValues. }
{$mode delphi}{$H+}
uses {$ifndef PXX}cwstring,{$endif} SysUtils, Variants, Classes;
type TDataSet = class private FRows: TList; FFields: TStringList; FCur: Integer; function GetFV(const n: string): Variant; procedure SetFV(const n: string; const v: Variant); public constructor Create(const f: string); destructor Destroy; override; procedure Append(const v: array of Variant); function Locate(const k: string; const v: Variant): Boolean; property FieldValues[const n: string]: Variant read GetFV write SetFV; default; end;
 PRow = ^TRow; TRow = record V: Variant; end;
constructor TDataSet.Create(const f: string); begin FRows := TList.Create; FFields := TStringList.Create; FFields.Delimiter := ';'; FFields.DelimitedText := f; FCur := -1; end;
destructor TDataSet.Destroy; var i: Integer; begin for i := 0 to FRows.Count - 1 do Dispose(PRow(FRows[i])); FRows.Free; FFields.Free; inherited; end;
procedure TDataSet.Append(const v: array of Variant); var r: PRow; begin New(r); r.V := VarArrayOf(v); FCur := FRows.Add(r); end;
function TDataSet.GetFV(const n: string): Variant; var p, i: Integer; l: TStringList; begin if Pos(';', n) = 0 then Exit(PRow(FRows[FCur]).V[FFields.IndexOf(n)]); l := TStringList.Create; try l.Delimiter := ';'; l.DelimitedText := n; Result := VarArrayCreate([0, l.Count - 1], varVariant); for i := 0 to l.Count - 1 do begin p := FFields.IndexOf(l[i]); Result[i] := PRow(FRows[FCur]).V[p]; end; finally l.Free; end; end;
procedure TDataSet.SetFV(const n: string; const v: Variant); begin PRow(FRows[FCur]).V[FFields.IndexOf(n)] := v; end;
function TDataSet.Locate(const k: string; const v: Variant): Boolean; var i, j: Integer; x: Variant; begin Result := False; for i := 0 to FRows.Count - 1 do begin FCur := i; x := GetFV(k); if not VarIsArray(x) then Result := x = v else begin Result := True; for j := 0 to VarArrayHighBound(x, 1) do if x[j] <> v[j] then Result := False; end; if Result then Exit; end; end;
var d: TDataSet;
begin d := TDataSet.Create('id;name;price'); d.Append([1, 'pen', 1.5]); d.Append([2, 'ink', 4.25]); d.Append([3, 'pen', 9]); WriteLn(d.Locate('id;name', VarArrayOf([3, 'pen']))); WriteLn(d['id'], d['name'], Double(d['price']):0:2); d['name'] := 'quill'; WriteLn(d['name'], d['id;name'][1]); WriteLn(d.Locate('name', 'ink'), d['id'], d.Locate('id', 77)); d.Free; end.
