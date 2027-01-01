program test_defaults_of_many_types_through_virtual_calls; {$mode delphi}
uses sysutils, classes;
type TE = (ea, eb); TFn = function(a: Integer; b: Integer = 5): Integer; TSm = array[0..2] of Byte; S3 = string[3];
 TB = class function gx(i: Integer): string; virtual; abstract; procedure v(x: TE = eb; y: Char = 'y'; z: Currency = 1.25; w: Int64 = 5000000000; p: Pointer = nil; o: TObject = nil); virtual; function r(s: S3 = 'rr'): S3; virtual; property P[i: Integer]: string read gx; default; end;
 TD = class(TB) function gx(i: Integer): string; override; procedure v(x: TE; y: Char; z: Currency; w: Int64; p: Pointer; o: TObject); override; end;
 TGen<X> = class function d(const a: X; n: Integer = 3): string; virtual; class function s(n: Integer = 4): Integer; virtual; end;
function TD.gx(i: Integer): string; begin result := 'g' + IntToStr(i); end;
procedure TB.v(x: TE; y: Char; z: Currency; w: Int64; p: Pointer; o: TObject); begin writeln(ord(x), y, z:0:2, w, p = nil, o = nil); end;
procedure TD.v(x: TE; y: Char; z: Currency; w: Int64; p: Pointer; o: TObject); begin write('D'); inherited v(x, y); inherited; end;
function TB.r(s: S3): S3; begin result := s + 'zz'; end;
function TGen<X>.d(const a: X; n: Integer): string; begin result := IntToStr(n * sizeof(a)); end; class function TGen<X>.s(n: Integer): Integer; begin result := n; end;
function af(a: Integer; b: Integer): Integer; begin result := a * 10 + b; end;
var b: TB; f: TFn; g: TGen<Int64>; l: TList; e: TComponent;
begin b := TD.Create; f := af; g := TGen<Int64>.Create; l := TList.Create; l.Add(b);
 b.v; b.v(ea); with b do begin v; writeln(r); writeln(r + 'q'); writeln(P[3], b[4]); end; writeln(b.r, b.r + 'k', length(b.r)); if b.r = 'rrz' then writeln('eq');
 writeln(f(1), f(1, 2)); writeln(g.d(1), g.d(1, 2), g.s, g.s + 1); TB(l[0]).v; (TObject(l[0]) as TB).v(eb, 'q'); writeln(TB(l[0]).r + 'm'); with TB(l[0]) do writeln(r + 'n'); TD(l[0]).v(ea, 'a', 1, 2, nil, nil);
end.
