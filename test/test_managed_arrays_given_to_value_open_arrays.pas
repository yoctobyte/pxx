program test_managed_arrays_given_to_value_open_arrays; {$mode objfpc}{$H+}
uses variants;
type D = array of string; DD = array of D; R = record a, b: array of Variant; d: DD; end; TRow = array[0..1] of string; DR = array of TRow;
 IFoo = interface end; TFoo = class(TInterfacedObject, IFoo) destructor Destroy; override; end; DI = array of IFoo; C = class x: DI; r: R; w: DR; end;
var live: Integer; c1: C; q: string;
destructor TFoo.Destroy; begin dec(live); inherited; end;
procedure os(x: array of string); begin x[0] := x[1] + 'k'; end;
procedure od(x: array of D); begin x[0] := x[1]; x[1] := nil; end;
procedure od2(x: array of D); begin od(x); write(x[0][0], length(x[1]), ' '); end;
procedure ov(x: array of Variant); begin x[0] := x[1] + 'k'; end;
procedure ov2(x: array of Variant); begin ov(x); write(x[0], ' '); end;
procedure oi(x: array of IFoo); begin x[0] := nil; end;
procedure ow(x: array of TRow); begin x[0] := x[1]; end;
function gi: DI; begin gi := c1.x; end;
function gw: DR; begin gw := c1.w; end;
procedure run; var i: Integer;
begin c1 := C.Create; setlength(c1.x, 2); for i := 0 to 1 do begin inc(live); c1.x[i] := TFoo.Create; end; oi(c1.x); write(live, c1.x[0] = nil, ' '); oi(gi); write(live, c1.x[0] = nil, ' ');
 c1.r.a := [q + 'a', q + 'b']; ov(c1.r.a); ov2(c1.r.a); write(c1.r.a[0], ' '); setlength(c1.r.d, 2, 2); c1.r.d[0][0] := q + 'c'; c1.r.d[1][0] := q + 'd'; od(c1.r.d); od2(c1.r.d); write(c1.r.d[0][0], length(c1.r.d[1]), ' '); os(c1.r.d[0]); write(c1.r.d[0][0], ' ');
 setlength(c1.w, 2); c1.w[0][0] := q + 'e'; c1.w[1][0] := q + 'f'; ow(c1.w); ow(gw); writeln(c1.w[0][0]); c1.free; end;
var h: PtrUInt; i: Integer;
begin q := 'q'; q := q + 'q'; run; h := getheapstatus.totalallocated; for i := 1 to 20 do run; writeln(getheapstatus.totalallocated - h, ' ', live); end.
