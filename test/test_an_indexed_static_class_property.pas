{ an indexed class property with static accessors, inside a method too }
{$mode objfpc}{$H+}
type TA = class
  N: Integer; class function GI(k: Integer): Integer; static; class procedure SI(k, v: Integer); static; class property I[k: Integer]: Integer read GI write SI;
  procedure Show3; class procedure Show4;
  end;
class function TA.GI(k: Integer): Integer; begin Result := k * 2; end;
class procedure TA.SI(k, v: Integer); begin WriteLn(k, ' ', v); end;
procedure TA.Show3; begin WriteLn(I[6]); I[3] := 4; WriteLn(Self.I[7]); Self.I[1] := 2; end;
class procedure TA.Show4; begin WriteLn(I[6]); I[3] := 4; end;
var a: TA; begin TA.Show4; a := TA.Create; a.Show3; WriteLn(a.I[8]); a.I[5] := 6; end.
