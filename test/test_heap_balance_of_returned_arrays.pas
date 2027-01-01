program test_heap_balance_of_returned_arrays; {$mode objfpc}{$H+}
uses variants;
type TF = array[1..2] of Variant; TFS = array[1..2] of string; IFoo = interface function N: Integer; end; TFoo = class(TInterfacedObject, IFoo) v: Integer; destructor Destroy; override; function N: Integer; end; TI = array[1..2] of IFoo;
 RV = record f: TF; s: TFS; i: TI; end; PV = ^TF;
var q, z: string; live: Integer;
function TFoo.N: Integer; begin N := v; end; destructor TFoo.Destroy; begin dec(live); v := -1; inherited; end;
function mi(n: Integer): IFoo; var t: TFoo; begin inc(live); t := TFoo.Create; t.v := n; mi := t; end;
function vf: TF; begin vf[1] := q + 'a'; vf[2] := 2.5; end;
function sf: TFS; begin sf[1] := q + 'a'; sf[2] := 'b' + q; end;
function fi: TI; begin fi[1] := mi(1); fi[2] := mi(2); end;
procedure junk; var a: array[0..9] of string; i: Integer; begin for i := 0 to 9 do a[i] := z + chr(65 + i); end;
procedure c0; var d: array of TF; begin setlength(d, 2); d[1] := vf; junk; writeln(d[1][1]); end;
procedure c1; var d: TF; begin d := vf; junk; writeln(d[1]); end;
procedure c2; var d: RV; begin d.f := vf; d.s := sf; d.i := fi; junk; writeln(d.f[1], d.s[1], d.i[2].N, live); end;
procedure c3; var d: array[0..1] of TF; begin d[1] := vf; d[0] := d[1]; junk; writeln(d[1][1], d[0][1]); end;
procedure c4; var d: PV; begin new(d); d^ := vf; junk; writeln(d^[1]); dispose(d); end;
procedure c5; var d: array of TFS; begin setlength(d, 2); d[1] := sf; junk; writeln(d[1][1]); end;
procedure c6; var d: array of TI; begin setlength(d, 2); d[1] := fi; junk; writeln(d[1][1].N, live); end;
procedure c7; var d: TI; begin d := fi; junk; writeln(d[1].N, live); d := fi; writeln(d[1].N, live); end;
procedure c8; var d: array of RV; e: RV; begin setlength(d, 1); d[0].f := vf; d[0].i := fi; d[0].s := sf; e := d[0]; d := nil; junk; writeln(e.f[1], e.s[2], e.i[1].N, live); end;
procedure c9; var d: array[0..1] of TFS; e: array[0..1] of TI; begin d[1] := sf; e[1] := fi; junk; writeln(d[1][1], e[1][2].N, live); end;
procedure all; begin c0; c1; c2; c3; c4; c5; c6; c7; c8; c9; end;
var h: PtrUInt; k: Integer;
begin q := 'q'; q := q + 'q'; z := 'zz'; z := z + 'z'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; c9; writeln; begin all; h := getheapstatus.totalallocated; for k := 1 to 5 do all; writeln(getheapstatus.totalallocated - h, ' ', live); end; writeln; end.
