{$mode delphi}{$H+}
unit localspecunit2;
interface
type TB<T> = class F: T; function G: T; end;
implementation
function TB<T>.G: T; begin Result := F; end;
end.
