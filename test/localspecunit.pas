{$mode objfpc}{$H+}
unit localspecunit;
interface
type generic TB<T> = class F: T; function G: T; end;
implementation
function TB.G: T; begin Result := F; end;
end.
