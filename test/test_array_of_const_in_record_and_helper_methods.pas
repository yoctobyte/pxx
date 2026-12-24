{$mode objfpc}{$H+}{$modeswitch advancedrecords}{$modeswitch typehelpers}
type R = record x: Integer; function N(const a: array of const; k: Integer): Integer; class function M(const a: array of const): Integer; static; end;
H = type helper for Integer class function G(const f: string; const a: array of const): Integer; static; function I(const a: array of const): Integer; end;
function R.N(const a: array of const; k: Integer): Integer; begin Result := x + Length(a) * k + a[1].VInteger; end;
class function R.M(const a: array of const): Integer; begin Result := High(a); end;
class function H.G(const f: string; const a: array of const): Integer; begin Result := Length(f) + Length(a) + a[0].VInteger; end;
function H.I(const a: array of const): Integer; begin Result := Self + Length(a); end;
var q: R; i: Integer;
begin q.x := 5; WriteLn(q.N(['a', 7], 10), ' ', R.M([1, 2, 'x']), ' ', Integer.G('abc', [40]), ' ', Integer.G('', [1, 2])); i := 3; WriteLn(i.I([1, True, 'x'])); end.
