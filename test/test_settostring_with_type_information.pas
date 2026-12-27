{ and StringToSet }
{$mode objfpc}{$H+}
uses TypInfo;
type TDay = (Mon, Tue, Wed); TDays = set of TDay;
var p: PTypeInfo; d: TDays;
begin p := TypeInfo(TDays); d := [Mon, Wed]; WriteLn(SetToString(p, 5, True), SetToString(p, Integer(d), False), SetToString(p, 0, True)); WriteLn(StringToSet(p, 'Mon,Tue'), StringToSet(p, '[Wed]')); end.
