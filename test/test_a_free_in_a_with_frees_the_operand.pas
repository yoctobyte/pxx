{ inside a method, plain and in finally }
{$mode objfpc}{$H+}
type TR = class destructor Destroy; override; end; TT = class procedure A; procedure B; procedure C; destructor Destroy; override; end;
destructor TR.Destroy; begin WriteLn('R'); inherited; end;
destructor TT.Destroy; begin WriteLn('T'); inherited; end;
procedure TT.A; begin with TR.Create do Free; end;
procedure TT.B; var r: TR; begin r := TR.Create; with r do Free; end;
procedure TT.C; begin with TR.Create do try WriteLn('c'); finally Free; end; end;
var t: TT; begin t := TT.Create; t.A; t.B; t.C; WriteLn('end'); t.Free; end.
