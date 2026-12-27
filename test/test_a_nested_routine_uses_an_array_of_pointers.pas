{ by reference and by absolute }
type R1 = array[1..100] of Double; R2 = array[1..100] of ^R1; P2 = ^R2;
var w: R2; z: R1;
procedure N(var al: P2); begin WriteLn(al^[2]^[3]:0:1); end;
procedure M(al: P2); begin WriteLn(al^[2]^[3]:0:1); end;
procedure O(var a: R2); begin WriteLn(a[2]^[3]:0:1); end;
procedure Q; var a: R2 absolute w; procedure I; begin WriteLn(a[2]^[3]:0:1); end; begin I; end;
var al: P2;
begin w[2] := @z; z[3] := 4.5; al := @w; N(al); M(al); O(w); Q; end.
