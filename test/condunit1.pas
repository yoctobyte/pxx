unit condunit1;
{$mode objfpc}
interface
uses condunit2;
{$if declared(Hidden)}const HI = 1;{$else}const HI = 0;{$endif}
{$if declared(Shown)}const SH = 1;{$else}const SH = 0;{$endif}
{$if declared(HidVar)}const HV = 1;{$else}const HV = 0;{$endif}
{$if declared(HidT)}const HT = 1;{$else}const HT = 0;{$endif}
{$if declared(HidC)}const HC = 1;{$else}const HC = 0;{$endif}
implementation
end.
