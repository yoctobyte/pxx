{ alone, in arrays, in records }
{$mode objfpc}{$H+}
type II = interface function N: Integer; end; TC = class(TInterfacedObject, II) function N: Integer; end; const NILO: II = nil; NA: array[0..1] of II = (nil, nil); CR: record i: II; n: Integer; end = (i: nil; n: 3);
function TC.N: Integer; begin Result := 7; end;
procedure P(const x: II); begin WriteLn(x = nil); end; var v: II = nil; procedure Q; const L: II = nil; var w: II = nil; begin WriteLn(L = NILO, w = nil); end;
begin P(NILO); P(NA[1]); v := TC.Create; WriteLn(v <> NILO, v.N); v := NILO; P(v); Q; WriteLn(CR.i = nil, CR.n); end.
