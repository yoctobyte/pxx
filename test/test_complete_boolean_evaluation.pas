{ both sides of and, or under B+ }
{$mode objfpc}{$H+}
{ B+ in every form }
uses SysUtils;
var n: Integer;
function A(r: Boolean; k: Integer): Boolean; begin Inc(n, k); A := r; end;
function L(r: LongBool; k: Integer): LongBool; begin Inc(n, k); L := r; end;
{$B+}
procedure Full; var b: Boolean; i: Integer;
begin
  n := 0; if A(False, 1) and A(True, 10) or A(True, 100) or A(False, 1000) then Write('T') else Write('F'); WriteLn(n);
  n := 0; i := 0; while (i < 3) and A(True, 1) do Inc(i); WriteLn(n);
  n := 0; b := False and A(True, 1); WriteLn(b, n); n := 0; b := True or A(True, 1); WriteLn(b, n);
  n := 0; b := L(False, 1) and L(True, 10); WriteLn(b, n); n := 0; repeat until A(True, 1) or A(False, 5); WriteLn(n); n := 0; b := not (A(True, 1) or A(True, 1)) and A(True, 1); WriteLn(b, n);
  {$push}{$B-} n := 0; b := A(False, 1) and A(True, 10); WriteLn(b, n); {$pop} n := 0; b := A(False, 1) and A(True, 10); WriteLn(b, n);
end;
{$BOOLEVAL OFF}
procedure Short; var b: Boolean; begin n := 0; b := A(False, 1) and A(True, 10); WriteLn(b, n); {$BOOLEVAL ON} n := 0; b := A(True, 1) or A(True, 10); WriteLn(b, n); end;
begin Full; Short; end.
