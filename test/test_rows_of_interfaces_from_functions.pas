program test_rows_of_interfaces_from_functions; {$mode objfpc}{$H+}
type TFS = array[1..2] of string; IFoo = interface function N: Integer; end; TFoo = class(TInterfacedObject, IFoo) v: Integer; function N: Integer; end; TI = array[1..2] of IFoo;
var q: string; 
function TFoo.N: Integer; begin N := v; end;
function mi(n: Integer): IFoo; var t: TFoo; begin t := TFoo.Create; t.v := n; mi := t; end;
function sf: TFS; begin sf[1] := q + 'a'; sf[2] := 'b' + q; end;
function fi: TI; begin fi[1] := mi(1); fi[2] := mi(2); end;
procedure c0; var e: array[0..1] of TI; begin e[1] := fi; writeln(e[1][2].N); end;
procedure c1; var e: array[0..1] of TI; begin e[1] := fi; writeln(e[1][1].N); end;
procedure c2; var e: array[0..1] of TI; begin e[0] := fi; writeln(e[0][2].N); end;
procedure c3; var e: array[0..1] of TFS; begin e[1] := sf; writeln(e[1][2], e[1][1]); end;
procedure c4; var e: array[0..1, 1..2] of IFoo; begin e[1, 2] := mi(2); writeln(e[1][2].N); end;
procedure c5; var e: array[0..1, 1..2] of IFoo; i: IFoo; begin e[1, 2] := mi(2); i := e[1][2]; writeln(i.N); writeln(e[1,2].N); end;
procedure c6; type T2 = array[0..1] of TI; var e: ^T2; i: IFoo; begin new(e); e^[1, 2] := mi(2); i := e^[1][2]; writeln(i.N); writeln(e^[1,2].N); writeln(e^[1][2].N); dispose(e); end;
procedure c7; var e: array of TI; begin setlength(e, 2); e[1] := fi; writeln(e[1][2].N, e[1, 1].N); end;
procedure c8; var e: array[0..1] of record x: array[1..2, 0..2] of IFoo; end; i, j: Integer; begin i := 1; j := 2; e[1].x[j, i] := mi(7); writeln(e[1].x[2][1].N, e[i].x[j][i].N, e[i].x[j, i].N); end;
begin q := 'q'; q := q + 'q'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; c8; writeln; end.
