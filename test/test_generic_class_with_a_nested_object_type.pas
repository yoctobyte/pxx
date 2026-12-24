{$mode delphi}
type TT<T> = class type TS = object F: T; end; end;
var x: TT<Integer>.TS;
begin x.F := 4; WriteLn(x.F); end.
