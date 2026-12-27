{ assignment, Include, var parameter, in a routine }
{$mode objfpc}{$H+}
type TE = (a, b, c); TS = set of TE;
const S1: set of Char = ['x']; S2: TS = [a]; S3: set of Byte = [];
procedure P(var s: TS); begin Include(s, c); end;
procedure Q; const L: set of Char = []; begin Include(L, 'q'); L := L + ['z']; WriteLn('q' in L, SizeOf(L) > 0); end;
begin S1 := ['y']; WriteLn('x' in S1, 'y' in S1); Include(S2, b); P(S2); WriteLn(a in S2, b in S2, c in S2); S3 := S3 + [4]; WriteLn(4 in S3); Q; end.
