{$mode objfpc}{$H+}
unit thirdunitlist;
interface
type generic TV<T> = class F: array of T; procedure Push(x: T); function N: Integer; end;
implementation
procedure TV.Push(x: T); begin SetLength(F, Length(F) + 1); F[High(F)] := x; end;
function TV.N: Integer; begin Result := Length(F); end;
end.
