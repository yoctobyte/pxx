{ FORWARD, Forward as a method name, SHR. }
{$mode objfpc}
type TF = function(x: Integer): Integer;
function FW(n: Integer; const s: string = ';'): Integer; FORWARD;
function G(n: Integer): Integer; overload; Forward;
procedure Plain; FORWARD ;
procedure Uses1; begin WriteLn(FW(2), G(3)); Plain; end;
function FW(n: Integer; const s: string): Integer; begin FW := n * 2; end;
function G(n: Integer): Integer; overload; begin G := n + 1; end;
procedure Plain; begin WriteLn('plain'); end;
type TCar = class procedure Forward(n: Integer); procedure Go; end;
procedure TCar.Forward(n: Integer); begin WriteLn('fwd', n); end;
procedure TCar.Go; begin Forward(1); Forward(2); end;
var c: TCar;
begin Uses1; c := TCar.Create; c.Go; c.Free; WriteLn(200 SHR 2, ' ', 200 Shr 1); end.
