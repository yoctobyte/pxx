{ the other unit has type sections }
{$mode delphi}
uses genericmap1, genericmap2;
var m: TMap;
begin m := TMap.Create; WriteLn(m.Find('b'), m.Find('c'), m.Find('x'), Nr); end.
