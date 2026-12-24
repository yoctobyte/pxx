{$mode objfpc}{$H+}
type T = class procedure Go; end; TBase = class end; TR = class function TBase(a: LongInt): LongInt; procedure G; end;
procedure T.Go; begin WriteLn('go ', ClassName); end;
function TR.TBase(a: LongInt): LongInt; begin Result := a + 1; end; procedure TR.G; begin WriteLn(TBase(3)); end;
begin T.Create.Go; T.Create().Go; TR.Create.G; end.
