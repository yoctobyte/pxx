{$mode delphi}
type TC<T> = class public type TEnum = class FL: TC<T>; function GetC: T; function M: Integer; property Current: T read GetC; end; private FCount: Integer; public property Count: Integer read FCount; end;
function TC<T>.TEnum.GetC: T; begin end; function TC<T>.TEnum.M: Integer; begin Result := FL.Count; end;
var c: TC<Integer>; e: TC<Integer>.TEnum; begin c := TC<Integer>.Create; c.FCount := 3; e := TC<Integer>.TEnum.Create; e.FL := c; WriteLn(e.M); end.
