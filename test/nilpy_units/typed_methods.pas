unit typed_methods;
interface
uses pylib;
type
  Box = class
    k: Integer;
    constructor Create;
    function vi(a, b: Integer; c: Integer = 9): Variant;
    function ii(a, b: Integer; c: Integer = 9): Integer;
    function vs(const s: AnsiString; n: Int64): Variant;
    function vv(const x: Variant; n: Integer): Variant;
    function vd(d: Double; f: Boolean): Variant;
    procedure p(n: Integer);
  end;
implementation
constructor Box.Create; begin k := 5; end;
function Box.vi(a, b: Integer; c: Integer): Variant; begin Result := a * 100 + b * 10 + c; end;
function Box.ii(a, b: Integer; c: Integer): Integer; begin Result := a * 100 + b * 10 + c; end;
function Box.vs(const s: AnsiString; n: Int64): Variant; begin Result := s + pystr_of(n); end;
function Box.vv(const x: Variant; n: Integer): Variant; begin Result := pystr_of(x) + pystr_of(Int64(n)); end;
function Box.vd(d: Double; f: Boolean): Variant; begin if f then Result := d * 2 else Result := d; end;
procedure Box.p(n: Integer); begin k := n; end;
end.
