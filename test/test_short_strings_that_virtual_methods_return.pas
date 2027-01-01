program test_short_strings_that_virtual_methods_return; {$mode objfpc}{$H+}
uses sysutils; 
var kase: Integer;
type S3 = string[3]; S20 = string[20]; TB = class function r(s: S3 = 'rr'): S3; virtual; function l: S20; virtual; function n: S3; function p: string; virtual; function w: string; end;
 I = interface function r: S3; end; TI = class(TInterfacedObject, I) function r: S3; end; TF = function: S3;
function TB.r(s: S3): S3; begin result := s + 'zz'; end; function TB.l: S20; begin result := 'long' + 'er'; end; function TB.n: S3; begin result := 'nn'; end; function TB.p: string; begin result := 'pp'; end;
function TI.r: S3; begin result := 'ir'; end; function ff: S3; begin result := 'ff'; end;
function TB.w: string; begin result := r + 'w' + l + n; end;
var b: TB; j: I; f: TF; s: string; z: S3;
procedure main;
begin b := TB.Create; j := TI.Create; f := @ff; case kase of
0: writeln(b.r + 'q'); 1: writeln(b.l + 'q'); 2: writeln(b.n + 'q'); 3: with b do writeln(r + 'q'); 4: with b do writeln(l + 'q'); 5: with b do writeln(n + 'q'); 6: with b do writeln(p + 'q');
7: writeln(b.w); 8: writeln(j.r + 'q'); 9: with j do writeln(r + 'q'); 10: writeln(f() + 'q'); 11: with b do begin s := 'a' + l + 'b'; writeln(s); end; 12: with b do begin z := l; s := l; writeln(z, s); end;
13: with b do if l = 'longer' then writeln('eq'); 14: with b do writeln(length(l), l[2], copy(l, 2, 3), pos('g', l)); 15: with b do begin s := r('1') + r('2'); writeln(s); end; 16: with b do writeln(r() + 'q'); 17: writeln(TB(b).l + 'c', (b as TB).l + 'd', TB(b).r + 'e'); 18: writeln(length(b.l), b.l[2], copy(b.l, 2, 3)); end; end;
begin for kase := 0 to 18 do main; end.
