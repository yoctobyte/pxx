{$mode objfpc}{$H+}
unit withhiddenmembers;
interface
type TR = class private procedure Pri; protected procedure NullV(s: TObject); virtual; public E: procedure(s: TObject) of object; N: Integer; procedure Run; destructor Destroy; override; function Parse: Integer; end;
implementation
procedure TR.Pri; begin WriteLn('R.Pri'); end;
procedure TR.NullV(s: TObject); begin WriteLn('R.NullV'); if N > 2 then Halt(3); Inc(N); if Assigned(E) then E(Self); end;
procedure TR.Run; begin NullV(nil); end;
destructor TR.Destroy; begin WriteLn('R.Destroy'); inherited; end;
function TR.Parse: Integer; begin Result := 7; end;
end.
