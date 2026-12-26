{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Variants;
type
  TPerson = class(TPersistent) private FName: string; FAge: Integer; FTags: TStrings; procedure SetTags(v: TStrings);
  public constructor Create; destructor Destroy; override; procedure Assign(Source: TPersistent); override; function Equals(Obj: TObject): Boolean; override; function GetHashCode: PtrInt; override; function ToString: ansistring; override;
  published property Name: string read FName write FName; property Age: Integer read FAge write FAge default 3; property Tags: TStrings read FTags write SetTags; end;
constructor TPerson.Create; begin FTags := TStringList.Create; end; destructor TPerson.Destroy; begin FTags.Free; inherited; end;
procedure TPerson.SetTags(v: TStrings); begin FTags.Assign(v); end;
procedure TPerson.Assign(Source: TPersistent); begin if Source is TPerson then begin Name := TPerson(Source).Name; Age := TPerson(Source).Age; Tags := TPerson(Source).Tags; end else inherited; end;
function TPerson.Equals(Obj: TObject): Boolean; begin Result := (Obj is TPerson) and SameText(TPerson(Obj).Name, Name) and (TPerson(Obj).Age = Age); end;
function TPerson.GetHashCode: PtrInt; begin Result := Length(Name) * 31 + Age; end;
function TPerson.ToString: ansistring; begin Result := Format('%s (%d) [%s]', [Name, Age, FTags.CommaText]); end;
var a, b: TPerson; v: Variant; o: TObject; m: TStringList; i: Integer;
begin
  a := TPerson.Create; b := TPerson.Create; a.Name := 'Ann'; a.Age := 41; a.Tags.Add('x y'); a.Tags.Add('z'); b.Assign(a); b.Tags.Delete(0); b.Name := 'ANN';
  WriteLn(a.ToString, ' ', b.ToString, ' ', a.Equals(b), ' ', b.GetHashCode = a.GetHashCode, ' ', a.Equals(nil)); o := b; WriteLn(o.ToString, ' ', o.Equals(a));
  try b.Assign(TStringList(nil)); WriteLn('?'); except on e: Exception do WriteLn(e.ClassName); end;
  v := a.Age; v := v + 0.5; WriteLn(VarToStr(v), ' ', VarIsNumeric(v), ' ', VarType(v) = varDouble); v := 'n=' + VarToStr(v); WriteLn(v); v := Null; WriteLn(VarIsNull(v), VarToStrDef(v, 'nul'));
  m := TStringList.Create; m.OwnsObjects := True; m.AddObject('b', a); m.AddObject('a', b); m.Sorted := True; for i := 0 to m.Count - 1 do WriteLn(m[i], ':', m.Objects[i].ToString); if m.Find('b', i) then WriteLn(i); m.Free;
end.
