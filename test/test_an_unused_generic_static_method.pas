{$mode delphi}{$H+}
{ A generic method marked `static;` or `inline;` that nothing calls was refused:
  bug-p-an-unused-generic-static-method-is-refused }
uses SysUtils;
type
  THelper = record helper for Integer function ToS: string; end;
  TA = class
    F: Integer;
    class function M<T>(a: T): T; static;
    class function N<T>(a: T; k: Integer): T; static; inline;
    class function P<T>(a: T): string; overload; static;
    class function P<T>(a: T; const s: string): string; overload; static;
    function Q<T>(a: T): Integer; inline;
    class var Count: Integer;
    class function Plain(a: Integer): Integer; static;
  end;
function THelper.ToS: string; begin Result := '<' + IntToStr(Self) + '>'; end;
class function TA.M<T>(a: T): T; begin Result := a; end;
class function TA.N<T>(a: T; k: Integer): T; begin Inc(Count, k); Result := a; end;
class function TA.P<T>(a: T): string; begin Result := 'one'; end;
class function TA.P<T>(a: T; const s: string): string; begin Result := 'two' + s; end;
function TA.Q<T>(a: T): Integer; begin Result := F + SizeOf(a); end;
class function TA.Plain(a: Integer): Integer; begin Result := a * 2; end;
var i: Integer = 4; o: TA;
begin
  WriteLn(i.ToS, TA.Plain(4));
  WriteLn(TA.N<Integer>(5, 1), ' ', TA.N<string>('ab', 2), ' ', TA.N<Double>(1.5, 3):0:1, ' ', TA.Count);
  WriteLn(TA.P<Integer>(1), TA.P<Integer>(1, 'x'), TA.P<string>('s'));
  o := TA.Create; o.F := 7; WriteLn(o.Q<Byte>(1), ' ', o.Q<Int64>(1)); o.Free;
end.
