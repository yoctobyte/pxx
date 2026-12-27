{ Fail(msg) and Fail(fmt, args) }
{$mode objfpc}{$H+}
uses SysUtils;
type EX = class(Exception); 
procedure RX(const m: string); begin raise EX.Create(m); end;
procedure RX(const f: string; const a: array of const); begin raise EX.CreateFmt(f, a); end;
type TN = class class function NodeType: Integer; virtual; class procedure Chk(var p: TN); end;
class function TN.NodeType: Integer; begin Result := 3; end;
class procedure TN.Chk(var p: TN); const S = 'bad %s'; begin RX(S, [p.ClassName]); end;
var n: TN;
begin n := TN.Create; try TN.Chk(n); except on e: EX do WriteLn(e.Message); end; end.
