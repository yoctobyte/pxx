unit names_scope_unit;
{$mode objfpc}{$H+}
interface
type
  TShape = class
  protected FKind: Integer;
  public
    Count: Integer;
    class var Made: Integer;
    const Limit = 7;
    function Name: string; virtual;
    procedure Show(const s: string);
    property Kind: Integer read FKind write FKind;
  end;
  TPt = record X, Y: Integer; end;
var Count: Integer = 100; X: Integer = 500; Title: string = 'unit-title';
const Limit = 70;
function Name: string;
procedure Show(const s: string);
implementation
function TShape.Name: string; begin Result := 'TShape.Name'; end;
procedure TShape.Show(const s: string); begin writeln('method ', s, ' ', Count, ' ', Limit, ' ', Name, ' ', names_scope_unit.Count, ' ', names_scope_unit.Limit, ' ', names_scope_unit.Name); end;
function Name: string; begin Result := 'names_scope_unit.Name'; end;
procedure Show(const s: string); begin writeln('unit ', s, ' ', Count, ' ', Limit); end;
end.
