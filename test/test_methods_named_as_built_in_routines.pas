{ Exit, Copy, Inc, High inside with }
{$mode objfpc}{$H+}
uses Classes;
type TL = class procedure Exit; function Copy(x: Integer): Integer; procedure Inc; procedure Break; function Ord(x: Integer): Integer; procedure Halt; function Read(x: Integer): Integer; function Write(x: Integer): Integer; function High: Integer; function Abs(x: Integer): Integer; function Assigned(x: Integer): Integer; end;
procedure TL.Exit; begin WriteLn('E'); end; procedure TL.Halt; begin WriteLn('halt'); end; procedure TL.Break; begin WriteLn('break'); end;
function TL.Copy(x: Integer): Integer; begin Result := x * 2; end; procedure TL.Inc; begin WriteLn('inc'); end; function TL.Ord(x: Integer): Integer; begin Result := x + 100; end;
function TL.Read(x: Integer): Integer; begin Result := x + 5; end; function TL.Write(x: Integer): Integer; begin Result := x + 6; end; function TL.High: Integer; begin Result := 9; end; function TL.Abs(x: Integer): Integer; begin Result := -x; end; function TL.Assigned(x: Integer): Integer; begin Result := x; end;
var l: TL; n: Integer; m: TMemoryStream;
begin l := TL.Create; m := TMemoryStream.Create; with l do begin n := Read(1); WriteLn(n, Write(2), ' ', Ord(3), ' ', Abs(4)); Inc; WriteLn(Copy(5)); WriteLn(High); WriteLn(Assigned(4)); Halt; Break; Exit; end;
with m do begin n := Write(n, 4); WriteLn(n, Write(n, 2)); Position := 0; if Read(n, 4) = 4 then WriteLn(n); end; end.
