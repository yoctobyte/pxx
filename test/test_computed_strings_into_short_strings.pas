program test_computed_strings_into_short_strings; {$mode objfpc}{$H+}
{ A string computed for a string[N] was never released. }
uses variants;
type S7 = string[7]; PS = ^S7; R = record b: Byte; s: S7; end; TC = class f: S7; procedure m; property p: S7 read f write f; end;
var gs: string; g: S7; h: PtrUInt; i: Integer; v: Variant; ws: string; ga: array[0..1] of S7;
function fn: string; begin fn := gs + 'y'; end;
function fs: S7; begin fs := gs + 'z'; end;
function fr: S7; begin result := gs + 'z'; end;
procedure vp(x: S7); begin if x = 'q' then halt(1); end;
procedure cp(const x: S7); begin if x = 'q' then halt(1); end;
procedure sp(const x: shortstring); begin if x = 'q' then halt(1); end;
procedure TC.m; begin f := gs + 'w'; end;
procedure a1; var s: S7; begin s := gs + 'x'; end;
procedure a2; var s: S7; begin s := fn; end;
procedure a3; var r1: R; begin r1.s := gs + 'x'; end;
procedure a4; var a: array[0..2] of S7; k: Integer; begin k := 1; a[k] := gs + 'x'; end;
procedure a5; var a: array of S7; begin setlength(a, 2); a[1] := gs + 'x'; end;
procedure a6; var p: PS; begin p := @g; p^ := gs + 'x'; end;
procedure a7; var s: S7; begin s := fs; end;
procedure a8; var s: S7; begin s := fr; end;
procedure a9; begin vp(gs + 'x'); end;
procedure b1; begin cp(gs + 'x'); end;
procedure b2; begin sp(gs + 'x'); end;
procedure b3; var c: TC; begin c := TC.create; c.m; c.p := gs + 'n'; c.free; end;
procedure b4; var s: S7; begin s := copy(gs, 1, 2); end;
procedure b5; var s: S7; begin v := 5; s := v; end;
procedure b6; var s: S7; begin s := 'q'; s := s + 'x' + s; end;
procedure b7; var s: S7; begin s := gs; s := string(gs); end;
procedure b8; begin if fs = gs then g := 'x'; if fs + 'x' = gs then g := 'x'; end;
procedure b9; begin with TC.create do begin f := gs + 'k'; free; end; end;
procedure c1; const k: array[0..1] of S7 = ('a', 'b'); begin ga[0] := k[1] + gs; ga := k; end;
procedure c2; var s, t: S7; begin s := gs; t := s + s; if t > s then s := t; end;
type TP = procedure;
procedure t(const n: string; f: TP); begin f; h := getheapstatus.totalallocated; for i := 1 to 1000 do f; write(n, ' ', int64(getheapstatus.totalallocated) - int64(h), '; '); end;
begin gs := 'ab'; gs := gs + 'c'; t('a1', @a1); t('a2', @a2); t('a3', @a3); t('a4', @a4); t('a5', @a5); t('a6', @a6); t('a7', @a7); t('a8', @a8); t('a9', @a9); t('b1', @b1); t('b2', @b2); t('b3', @b3); t('b4', @b4); t('b5', @b5); t('b6', @b6); t('b7', @b7); t('b8', @b8); t('b9', @b9); t('c1', @c1); t('c2', @c2); writeln; end.
