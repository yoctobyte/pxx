{ declared() sees the interface of a used unit only }
uses condunit2, condunit1;
{$if declared(Hidden)}const PI2 = 1;{$else}const PI2 = 0;{$endif}
{$if declared(HidVar)}const PV = 1;{$else}const PV = 0;{$endif}
{$if declared(HidT)}const PT = 1;{$else}const PT = 0;{$endif}
{$if declared(HidC)}const PC = 1;{$else}const PC = 0;{$endif}
begin writeln(HI, SH, HV, HT, HC, PI2, PV, PT, PC); end.
