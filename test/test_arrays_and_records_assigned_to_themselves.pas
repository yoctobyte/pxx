program test_arrays_and_records_assigned_to_themselves; {$mode objfpc}{$H+}
uses variants;
type IFoo = interface function N: Integer; end; TFoo = class(TInterfacedObject, IFoo) function N: Integer; end;
 RV = record v: Variant; s: string; end; RA = record v: array[0..1] of Variant; end; RD = record d: array of string; i: IFoo; end; A1 = array[0..1] of Variant; AR = array[0..1] of RV; AI = array[0..1] of IFoo; AD = array[0..1] of array of string; AX = array[0..1] of RD; O = object v: Variant; end;
var q: string;
function TFoo.N: Integer; begin N := 7; end;
procedure x1(var a, b: RV); begin a := b; end;
procedure x2(var a, b: RA); begin a := b; end;
procedure x3(var a, b: RD); begin a := b; end;
procedure x4(var a, b: A1); begin a := b; end;
procedure x5(var a, b: AR); begin a := b; end;
procedure x6(var a, b: AI); begin a := b; end;
procedure x7(var a, b: AD); begin a := b; end;
procedure x8(var a, b: AX); begin a := b; end;
procedure x9(var a, b: Variant); begin a := b; end;
procedure c0; var r: RV; begin r.v := q + 'a'; r.s := q + 'b'; r := r; x1(r, r); write(string(r.v), r.s); end;
procedure c1; var r: RA; begin r.v[1] := q + 'a'; r := r; x2(r, r); write(string(r.v[1])); end;
procedure c2; var r: RD; begin setlength(r.d, 2); r.d[1] := q + 'a'; r.i := TFoo.Create; r := r; x3(r, r); write(r.d[1], r.i.N); end;
procedure c3; var r: A1; begin r[1] := q + 'a'; r := r; x4(r, r); write(string(r[1])); end;
procedure c4; var r: AR; begin r[1].v := q + 'a'; r[1].s := q + 'b'; r := r; x5(r, r); write(string(r[1].v), r[1].s); end;
procedure c5; var r: AI; begin r[1] := TFoo.Create; r := r; x6(r, r); write(r[1].N); end;
procedure c6; var r: AD; begin setlength(r[1], 1); r[1][0] := q + 'c'; r := r; x7(r, r); write(r[1][0]); end;
procedure c7; var r: AX; begin setlength(r[1].d, 1); r[1].d[0] := q + 'c'; r[1].i := TFoo.Create; r := r; x8(r, r); write(r[1].d[0], r[1].i.N); end;
procedure c8; var r: Variant; begin r := q + 'c'; r := r; x9(r, r); write(string(r)); end;
procedure c9; var d: array of RV; i, j: Integer; begin setlength(d, 2); d[1].v := q + 'd'; i := 1; j := 1; d[i] := d[j]; write(string(d[1].v)); end;
procedure all; begin c0; c1; c2; c3; c4; c5; c6; c7; c8; c9; end;
var h: PtrUInt; i: Integer;
begin q := 'q'; q := q + 'r'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; c9; writeln; begin all; h := getheapstatus.totalallocated; for i := 1 to 9 do all; write(getheapstatus.totalallocated - h); end; writeln; writeln; end.
