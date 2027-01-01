program test_delete_and_insert_of_nothing; {$mode objfpc}{$H+}{$modeswitch arrayoperators}
type T1 = array of Double; T2 = array[0..1] of T1; T3 = array of T2; T4 = array[1..2] of T3; HR = record y: T4; end; F2 = array[0..1] of T1; F3 = array[0..1] of array of T1; F4 = array[0..1] of array of string;
procedure fl(out x: T4); begin setlength(x[1], 2); setlength(x[2], 2); setlength(x[1][1][1], 3); end;
procedure fl3(out x: T3); begin setlength(x, 2); setlength(x[1][1], 3); end;
function r4(x: T4): T4; begin r4 := x; end;
function r4c(const x: T4): T4; begin r4c := x; end;
function r3(x: T3): T3; begin r3 := x; end;
function f2f(x: F2): F2; begin f2f := x; end;
function f3f(x: F3): F3; begin f3f := x; end;
function f4f(x: F4): F4; begin f4f := x; end;
procedure v4(x: T4); begin if length(x[1]) = 7 then halt; end;
procedure a1; var a: T4; begin fl(a); v4(a); end;
procedure a2; var a, b: T4; begin fl(a); b := a; end;
procedure a3; var a, b: T4; begin fl(a); b := r4(a); end;
procedure a4; var a, b: T4; begin fl(a); b := r4c(a); end;
procedure a5; var a, b: T3; begin fl3(a); b := r3(a); end;
procedure a6; var a, b: F2; begin setlength(a[1], 2); b := f2f(a); end;
procedure a7; var a, b: F3; begin setlength(a[1], 2, 2); b := f3f(a); end;
procedure a8; var a, b: F4; begin setlength(a[1], 2); b := f4f(a); b := f4f(a); end;
procedure a9; var a: T4; begin fl(a); r4c(a); r4c(a); end;
type TP = procedure;
procedure t(const n: string; f: TP); var h: PtrUInt; i: Integer; begin write(n, ' '); f; h := getheapstatus.totalallocated; for i := 1 to 100 do f; write(int64(getheapstatus.totalallocated) - int64(h), '; '); end;
type IA = array of Integer; var x, y, e: IA; i: Integer;
procedure chk(const s: string); begin y[0] := 99; write(s, ' ', length(x), ' '); if length(x) > 0 then write(x[0]); writeln; x := nil; setlength(x, 2); x[0] := 1; x[1] := 2; y := x; end;
begin t('a1', @a1); t('a2', @a2); t('a3', @a3); t('a4', @a4); t('a5', @a5); t('a6', @a6); t('a7', @a7); t('a8', @a8); t('a9', @a9); writeln;
 y := nil; setlength(y, 1); chk('start'); delete(x, 2, 1); chk('past'); delete(x, 1, 0); chk('zero'); delete(x, 1, 1); chk('last'); delete(x, -1, 2); chk('neg'); delete(x, -1, 1); chk('neg1'); delete(x, 0, -1); chk('negc'); insert(e, x, 1); chk('insempty'); insert(e, x, 5); chk('insfar'); delete(x, 5, 3); chk('far'); setlength(x, 2); chk('setlen same'); x := copy(x); chk('copy'); delete(x, -3, 9); chk('neg3'); x := concat(x, e); chk('concat'); x := x + e; chk('plus'); end.
