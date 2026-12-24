{$mode objfpc}{$modeswitch advancedrecords}
uses SysUtils;
type TR = record class var a: Integer; class constructor Mk; end;
TC = class class var Count: LongInt; class constructor Init; class procedure P; end; TD = class(TC) end;
class procedure TC.P; begin WriteLn('P ', ClassName); end;
class constructor TC.Init; begin Count := 100; WriteLn('init ', ClassName); P; end;

class constructor TR.Mk; begin a := 7; end;
begin WriteLn(TC.Count, ' ', TR.a); end.
