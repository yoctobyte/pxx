{ two routines }
{$mode delphi}
type TM = function(constref a: Integer): Integer of object; TR = interface function Invoke(const a: Integer): Integer; end;
TX = class(TInterfacedObject, TR) function Invoke(const a: Integer): Integer; end;
procedure K(const x: TM); overload; begin WriteLn('m'); end; procedure K(const x: TR); overload; begin WriteLn('r ', x.Invoke(3)); end;
function TX.Invoke(const a: Integer): Integer; begin Result := a; end;
var r: TR; m: TM;
begin r := TX.Create; m := nil; K(r); K(m); K(TX.Create); end.
