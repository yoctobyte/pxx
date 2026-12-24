{$mode objfpc}{$H+}{$modeswitch typehelpers}{$modeswitch advancedrecords}
type H = type helper for Integer
  class function P(const s: string): Integer; overload; static;
  class function P(const s: string; k: Integer): Integer; overload; static;
  class function T(v: Integer): string; overload; static;
  function T: string; overload;
end;
R = record x: Integer;
  class function P(const s: string): Integer; overload; static;
  class function P(const s: string; k: Integer): Integer; overload; static;
end;
class function H.P(const s: string): Integer; begin Result := Length(s); end;
class function H.P(const s: string; k: Integer): Integer; begin Result := Length(s) + k; end;
class function H.T(v: Integer): string; begin Str(v, Result); end;
function H.T: string; begin Str(Self + 1, Result); end;
class function R.P(const s: string): Integer; begin Result := Length(s); end;
class function R.P(const s: string; k: Integer): Integer; begin Result := Length(s) + k; end;
var i: Integer;
begin WriteLn(R.P('abc'), R.P('abc', 5)); i := 7; WriteLn(i.T); WriteLn(Integer.T(9)); WriteLn(Integer.P('ab')); WriteLn(Integer.P('ab', 3)); end.
