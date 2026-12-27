{ protected and private members of another unit, Free in a with }
{$mode objfpc}{$H+}
uses withhiddenmembers;
type TT = class K: Integer; procedure NullV(s: TObject); procedure Pri; procedure Hook(r: TR); procedure Go; procedure Hook2; destructor Destroy; override; end;
procedure TT.NullV(s: TObject); begin WriteLn('T.NullV ', K); end;
procedure TT.Pri; begin WriteLn('T.Pri'); end;
procedure TT.Hook(r: TR); begin with r do begin E := @NullV; NullV(nil); Pri; end; end;
procedure TT.Go; var j: Integer; begin with TR.Create do try j := Parse; WriteLn(j); finally Free; end; end;
procedure TT.Hook2; var r: TR; begin r := TR.Create; with r do begin N := 0; E := @Self.NullV; end; r.Run; r.Free; end;
destructor TT.Destroy; begin WriteLn('T.Destroy'); inherited; end;
var t: TT; r: TR; begin t := TT.Create; t.K := 5; r := TR.Create; t.Hook(r); r.Run; r.Free; t.Go; t.Hook2; t.Free; end.
