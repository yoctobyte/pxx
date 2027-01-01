program test_heap_balance_of_fixed_arrays; {$mode objfpc}{$H+}
type T1 = array of Integer; T2 = array[-1..-1] of T1; T3 = array[5..6] of T2; PR = ^T3; HR = record x: Byte; y: T3; end;
 D2 = array of T1; F1 = array[5..5] of D2; HF = record x: Byte; y: F1; end; PF = ^F1; G1 = array[5..6] of T1; HG = record x: Byte; y: G1; end; PG = ^G1; PH = ^HF;
 R3 = packed record a, b: Byte; s: string; t: string; end;
procedure f3(out x: T3); begin setlength(x[5][-1], 2); setlength(x[6][-1], 3); end;
procedure ff(out x: F1); begin setlength(x[5], 2, 2); x[5][1][1] := 7; end;
procedure fg(out x: G1); begin setlength(x[5], 2); setlength(x[6], 2); x[6][1] := 7; end;
procedure a1; var a: T3; begin f3(a); end;
procedure a2; var a: PR; begin new(a); f3(a^); dispose(a); end;
procedure a3; var a: HR; begin f3(a.y); end;
procedure a4; var a: F1; begin ff(a); end;
procedure a5; var a: PF; begin new(a); ff(a^); dispose(a); end;
procedure a6; var a: HF; begin ff(a.y); end;
procedure a7; var a: HF; b: F1; begin ff(b); a.y := b; if a.y[5][1][1] <> 7 then write('bad7 '); end;
procedure a8; var a: HF; b: F1; begin ff(a.y); b := a.y; if b[5][1][1] <> 7 then write('bad8 '); end;
procedure a9; var a: HG; b: G1; begin fg(b); a.y := b; if a.y[6][1] <> 7 then write('bad9 '); end;
procedure b1; var a: HG; b: G1; begin fg(a.y); b := a.y; if b[6][1] <> 7 then write('badb1 '); end;
procedure b2; var a: PG; b: G1; begin new(a); fg(b); a^ := b; if a^[6][1] <> 7 then write('badb2 '); dispose(a); end;
procedure b3; var a: PF; b: F1; begin new(a); ff(b); a^ := b; b := a^; if a^[5][1][1] <> 7 then write('badb3 '); dispose(a); end;
procedure b4; var a: PR; b: T3; begin new(a); f3(b); a^ := b; b := a^; if length(a^[6][-1]) <> 3 then write('badb4 '); dispose(a); end;
procedure b5; var a: HR; b: T3; begin f3(b); a.y := b; b := a.y; if length(a.y[6][-1]) <> 3 then write('badb5 '); end;
procedure i3(out x: R3); begin x.s := 'a'; x.s := x.s + 'b'; x.t := x.s + 'c'; x.a := 1; end;
function r(x: R3): R3; begin r := x; end;
function rn: R3; begin i3(result); end;
procedure b6; var a: R3; begin a := rn; if a.t <> 'abc' then write('badb6 '); end;
procedure b7; var a: R3; begin a := r(rn); if a.t <> 'abc' then write('badb7 '); end;
procedure b8; var a: array of R3; begin setlength(a, 1); a[0] := r(rn); if a[0].t <> 'abc' then write('badb8 '); end;
procedure b9; var a, b: PH; begin new(a); new(b); ff(a^.y); b^.y := a^.y; if b^.y[5][1][1] <> 7 then write('badb9 '); dispose(a); dispose(b); end;
type TP = procedure;
procedure t(const n: string; f: TP); var h: PtrUInt; i: Integer; begin write(n, ' '); f; h := getheapstatus.totalallocated; for i := 1 to 100 do f; write(int64(getheapstatus.totalallocated) - int64(h), '; '); end;

begin t('a1', @a1); t('a2', @a2); t('a3', @a3); t('a4', @a4); t('a5', @a5); t('a6', @a6); t('a7', @a7); t('a8', @a8); t('a9', @a9); t('b1', @b1); t('b2', @b2); t('b3', @b3); t('b4', @b4); t('b5', @b5); t('b6', @b6); t('b7', @b7); t('b8', @b8); t('b9', @b9); writeln; end.
