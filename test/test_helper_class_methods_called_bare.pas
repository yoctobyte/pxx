{ Static and class methods of a class helper by bare name, from methods and class methods. }
program a7;
{$mode objfpc}{$H+}
type TC = class procedure N; class procedure CN; class procedure Own; end;
 TH = class helper for TC class function St: string; static; class function CM(x: Integer): Integer; procedure Inst; class procedure Own; end;
class procedure TC.Own; begin WriteLn('own'); end;
class procedure TH.Own; begin WriteLn('helper own'); end;
class function TH.St: string; begin Result := 's'; end;
class function TH.CM(x: Integer): Integer; begin Result := x * 2; end;
procedure TH.Inst; begin WriteLn('inst ', St, CM(4)); N; end;
procedure TC.N; begin St; WriteLn(St, CM(3)); CM(1); Own; end;
class procedure TC.CN; begin St; WriteLn(St, CM(5)); CM(2); Own; end;
var c: TC;
begin c := TC.Create; c.N; TC.CN; c.Inst; end.
