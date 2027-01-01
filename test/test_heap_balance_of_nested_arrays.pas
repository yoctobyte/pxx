program test_heap_balance_of_nested_arrays; {$mode objfpc}{$H+}
type S3 = array of array[0..1] of string; RW = record r: S3; end; S4 = array[1..2] of S3; SI = array of string; RI = record r: array of SI; end; RJ = record r: array of array of string; end;
RK = record r: array of record a, b: string; end; end;
var q: string;
procedure a1; var d: array of RW; begin setlength(d, 2); setlength(d[1].r, 2); d[1].r[1][1] := q + 'x'; end;
procedure a2; var d: RW; begin setlength(d.r, 2); d.r[1][1] := q + 'x'; end;
procedure a3; var d: array[0..1] of RW; begin setlength(d[1].r, 2); d[1].r[1][1] := q + 'x'; end;
procedure a4; var d: array of S3; begin setlength(d, 2, 2); d[1][1][1] := q + 'x'; end;
procedure a5; var d: array of RI; begin setlength(d, 2); setlength(d[1].r, 2, 2);  d[1].r[1][1] := q + 'x'; end;
procedure a6; var d: array of RK; begin setlength(d, 2); setlength(d[1].r, 2);  d[1].r[1].b := q + 'x'; end;
procedure a7; var d: S4; begin setlength(d[1], 2);  d[1][1][1] := q + 'x'; end;
procedure vs(x: S4); begin end;
procedure a8; var d: S4; begin setlength(d[1], 2);  vs(d); end;
procedure a9; var d: S4; begin setlength(d[1], 2);  d[1][1][1] := q + 'x'; vs(d); setlength(d[1], 0); end;
procedure vo(x: array of S3); begin end;
procedure b1; var d: S4; begin setlength(d[1], 2);  d[1][1][1] := q + 'x'; vo(d); end;
procedure b2; var d: array[0..1] of RW; e: array of RW; begin setlength(d[1].r, 2);  d[1].r[1][1] := q + 'x'; setlength(e, 2); e[1] := d[1]; end;
type TP = procedure;
procedure t(const n: string; f: TP); var h: PtrUInt; i: Integer; begin write(n, ' '); f; h := getheapstatus.totalallocated; for i := 1 to 100 do f; write(int64(getheapstatus.totalallocated) - int64(h), '; '); end;
begin q := 'a'; t('a1', @a1); t('a2', @a2); t('a3', @a3); t('a4', @a4); t('a5', @a5); t('a6', @a6); t('a7', @a7); t('a8', @a8); t('a9', @a9); t('b1', @b1); t('b2', @b2); writeln; end.
