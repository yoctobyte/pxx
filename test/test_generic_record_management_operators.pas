{ Initialize and Finalize of a generic record run. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type generic TSG<T> = record N: Integer; V: string; class operator Initialize(var a: TSG); class operator Finalize(var a: TSG); end;
class operator TSG.Initialize(var a: TSG); begin a.N := 7; WriteLn('ini'); end;
class operator TSG.Finalize(var a: TSG); begin WriteLn('fin', a.N); end;
type TS = specialize TSG<string>;
procedure T; var x: TS; begin WriteLn(x.N); end;
begin T; end.
