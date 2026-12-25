{ Array fields in nested records, of records, in two dimensions and of Char. }
{$mode objfpc}{$H+}
type TP = record x, y: Integer; end; TQ = record p: array[3..4] of TP; m: array[0..1, 1..2] of TP; w: array[-1..1] of Word; end;
 TO1 = record a: Byte; q: TQ; qq: array[0..1] of TQ; c: array[0..3] of Char; t: array[1..2] of string[5]; f: array[0..1] of Double; g: TGUID; d: array of Integer; z: Integer; end;
const Q1: TQ = (p: ((x: 1; y: 2), (x: 3; y: 4)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 12))); w: (13, 14, 15));
 O: TO1 = (a: 1; q: (p: ((x: 1; y: 2), (x: 3; y: 4)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 12))); w: (13, 14, 15)); qq: ((p: ((x: 21; y: 2), (x: 3; y: 4)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 12))); w: (13, 14, 15)), (p: ((x: 31; y: 2), (x: 3; y: 34)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 42))); w: (13, 14, 45)));
  c: 'abcd'; t: ('one', 'two'); f: (1.5, 2.5); g: (D1: 1; D2: 2; D3: 3; D4: (1, 2, 3, 4, 5, 6, 7, 8)); d: (4, 5, 6); z: 99);
procedure S(const o: TO1); begin WriteLn(o.a, o.q.p[4].y, ' ', o.q.m[1, 2].y, ' ', o.q.w[1], ' ', o.qq[1].p[3].x, ' ', o.qq[1].m[1, 2].y, ' ', o.qq[1].w[1], o.qq[0].p[3].x, o.c[3], o.c[0], o.t[2], o.f[1]:0:1, o.g.D4[7], ' ', Length(o.d), o.z); end;
procedure L; const O2: TO1 = (a: 1; q: (p: ((x: 1; y: 2), (x: 3; y: 4)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 12))); w: (13, 14, 15)); qq: ((p: ((x: 21; y: 2), (x: 3; y: 4)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 12))); w: (13, 14, 15)), (p: ((x: 31; y: 2), (x: 3; y: 34)); m: (((x: 5; y: 6), (x: 7; y: 8)), ((x: 9; y: 10), (x: 11; y: 42))); w: (13, 14, 45)));
  c: 'abcd'; t: ('one', 'two'); f: (1.5, 2.5); g: (D1: 1; D2: 2; D3: 3; D4: (1, 2, 3, 4, 5, 6, 7, 8)); d: (4, 5, 6); z: 99);
begin S(O2); end;
begin WriteLn(Q1.p[3].x, Q1.p[4].y, Q1.m[0, 2].x, ' ', Q1.m[1, 1].y, ' ', Q1.w[-1]); S(O); L; end.
