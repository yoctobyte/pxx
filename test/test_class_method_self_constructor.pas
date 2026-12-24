{$mode objfpc}{$H+}
type TB = class n: LongInt; constructor Create; virtual; constructor Num(a: LongInt); virtual; class function Mk: TB; virtual; class function Mk2: TB; class function Mk3: TB; class function Nm: string; virtual; class procedure P; class procedure St(k: LongInt); virtual; end; TD = class(TB) constructor Create; override; class function Nm: string; override; end;
constructor TB.Create; begin n := 1; end; constructor TB.Num(a: LongInt); begin n := a; end; constructor TD.Create; begin inherited Create; n := n + 10; end;
class function TB.Mk: TB; begin Result := Self.Create; end; class function TB.Mk2: TB; begin Result := Create; end; class function TB.Mk3: TB; begin Result := Self.Num(33); end;
class function TB.Nm: string; begin Result := 'TB'; end; class function TD.Nm: string; begin Result := 'TD'; end; class procedure TB.P; begin Self.St(4); WriteLn(Self.Nm, Nm, Self.ClassName, ClassName, Self.InheritsFrom(TD)); end;
class procedure TB.St(k: LongInt); begin WriteLn(k, ClassName); end;
begin WriteLn(TD.Mk.n, TB.Mk.n, TD.Mk2.n, TD.Mk3.n, TD.Mk.ClassName, TD.Mk2.ClassName, TD.Mk3.ClassName); TD.P; TB.P; end.
