{ A hundred thousand rounds keep the heap level. }
{$mode objfpc}{$H+}
uses SysUtils; type TM = record S: string; A: array of Integer; end; TC = class M: TM; end; var i, n: Integer; h0: PtrUInt; c: TC; a: array[0..1] of TM;
function F(k: Integer): TM; begin F.S := Copy('abcdefgh', 1, k mod 8 + 1); SetLength(Result.A, 3); end;
procedure P(k: Integer); begin with F(k) do Inc(n, Length(S) + Length(A)); with a[k and 1] do S := Copy('zzzzzz', 1, k mod 5 + 1); with c.M do begin SetLength(A, k mod 5); Inc(n, Length(A)); end; end;
begin c := TC.Create; for i := 1 to 2000 do P(i); h0 := GetHeapStatus.TotalAllocated; for i := 1 to 100000 do P(i); WriteLn(n, ' ', GetHeapStatus.TotalAllocated <= h0 + 2000); end.
