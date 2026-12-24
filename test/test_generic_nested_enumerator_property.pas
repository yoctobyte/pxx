{$mode delphi}
type TC = class public type TEnum = class FL: TC; function GetC: Integer; function M: Integer; property Current: Integer read GetC; end; private FCount: Integer; public property Count: Integer read FCount; end;
function TC.TEnum.GetC: Integer; begin end; function TC.TEnum.M: Integer; begin Result := FL.Count; end;
var c: TC; e: TC.TEnum; begin c := TC.Create; c.FCount := 3; e := TC.TEnum.Create; e.FL := c; WriteLn(e.M); end.
