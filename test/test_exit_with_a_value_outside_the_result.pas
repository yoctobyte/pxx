{ R+: Exit(x) of a subrange and of a Byte }
{$mode objfpc}{$R+}
uses SysUtils;
type TS = 1..10;
function A(x: Integer): TS; begin Exit(x); end;
function B(x: Integer): TS; begin if x > 0 then Exit(x); Result := 1; end;
function C(x: Integer): Byte; begin Exit(x); end;
var i: Integer;
begin i := 11; try WriteLn(A(i)); except WriteLn('ea'); end; try WriteLn(B(i)); except WriteLn('eb'); end; i := 300; try WriteLn(C(i)); except WriteLn('ec'); end; end.
