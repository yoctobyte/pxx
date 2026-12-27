{ methods named Write, Read and WriteLn }
{$mode objfpc}{$H+}
type TA = class function Write(x: Integer): Integer; virtual; function Read(x: Integer): Integer; virtual; procedure WriteLn(s: string); end; TB = class(TA) function Write(x: Integer): Integer; override; procedure Z(q: Integer); end;
function TA.Write(x: Integer): Integer; begin Result := x + 1; end;
function TA.Read(x: Integer): Integer; begin Result := x + 2; end;
procedure TA.WriteLn(s: string); begin System.WriteLn('A:', s); end;
function TB.Write(x: Integer): Integer; begin Result := inherited Write(x) * 10; end;
procedure TB.Z(q: Integer); var r: Integer; begin r := inherited Write(q); r := r + inherited Read(q); inherited Write(q); inherited WriteLn('k'); System.WriteLn(r, ' ', Write(2), ' ', Read(3)); WriteLn('own'); end;
begin TB.Create.Z(5); end.
