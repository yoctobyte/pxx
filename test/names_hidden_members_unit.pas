unit names_hidden_members_unit;
{$mode delphi}
interface
type
  TUA = class F: Integer; function M: Integer; function GP: Integer; property P: Integer read GP; end;
  TUB = class(TUA) private M: string; P: string; strict private F: string; public procedure SetAll; function Show: string; end;
implementation
function TUA.M: Integer; begin Result := 11; end;
function TUA.GP: Integer; begin Result := 22; end;
procedure TUB.SetAll; begin M := 'pm'; P := 'pp'; F := 'pf'; TUA(Self).F := 33; end;
function TUB.Show: string; begin Result := M + P + F; end;
end.
