{ members of an enumeration nested in a generic of a unit }
{$mode objfpc}{$H+}
uses ugenenums;
type TB = specialize TA<Integer>;
var b: TB;
begin b := TB.Create; b.E := TB.TE.eTwo; WriteLn(b.Is2, b.InS([eOne]), b.InS([eOne, eTwo])); end.
