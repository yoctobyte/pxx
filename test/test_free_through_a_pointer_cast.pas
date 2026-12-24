{$mode objfpc}
type PObj = ^TObject; TA = class procedure M; destructor Destroy; override; end; PA = ^TA;
procedure TA.M; begin WriteLn('m'); end;
destructor TA.Destroy; begin WriteLn('d'); inherited; end;
var a: TA; p: PA;
begin a := TA.Create; p := @a; PA(@a)^.M; PA(p)^.M; p^.M; p^.Free; a := TA.Create; PObj(@a)^.Free; end.
