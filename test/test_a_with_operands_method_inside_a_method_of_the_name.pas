{ other parameter counts }
{$mode objfpc}{$H+}
type TI = class n: Integer; protected procedure Load(a, b: Integer); virtual; abstract; procedure Two(a: Integer); end; TI2 = class(TI) protected procedure Load(a, b: Integer); override; end; TC = class function Add: TObject; procedure Load(a: Integer); procedure Two(a, b: Integer); procedure Go; end;
procedure TI.Two(a: Integer); begin WriteLn('I2 ', a); end; procedure TI2.Load(a, b: Integer); begin WriteLn('I ', a, b); end;
function TC.Add: TObject; begin Result := TI2.Create; end; procedure TC.Two(a, b: Integer); begin end;
procedure TC.Load(a: Integer); begin WriteLn('C ', a); with Add as TI do Load(a, 5); with TI(Add) do begin Load(1, 2); Two(7); end; end; procedure TC.Go; var x: TI; begin x := TI2.Create; with x do Load(3, 4); Load(9); end;
begin TC.Create.Go; end.
