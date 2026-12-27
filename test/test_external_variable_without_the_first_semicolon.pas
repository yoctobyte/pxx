{ x: cint cvar; external; }
{$mode objfpc}
{$linklib c}
uses ctypes;
var optind: cint cvar; external;
    opterr: cint; external name 'opterr';
    z: Integer;
begin z := optind + opterr; writeln(z); end.
