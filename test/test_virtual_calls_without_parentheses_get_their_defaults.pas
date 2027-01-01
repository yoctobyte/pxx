program test_virtual_calls_without_parentheses_get_their_defaults; {$mode objfpc}{$H+}
type S5 = string[5]; TS = set of (za, zb); IT = interface ['{11111111-2222-3333-4444-555555555555}'] procedure p(a: Integer = 7; const s: string = 'is'; const k: S5 = 'ik'); function q(a: Integer = 8): Integer; end;
 T = class(TInterfacedObject, IT) class function mk: T; procedure p(a: Integer = 7; const s: string = 'is'; const k: S5 = 'ik'); virtual; function q(a: Integer = 8): Integer; virtual; procedure own; virtual; procedure m(const e: S5 = 'mm'; d: Double = 2.5; v: TS = [zb]); virtual; class procedure cv(a: Integer = 6); virtual; constructor Create(a: Integer = 3; const s: S5 = 'cs'); virtual; end;
 U = class(T) procedure p(a: Integer = 9; const s: string = 'us'; const k: S5 = 'uk'); override; procedure m(const e: S5 = 'um'; d: Double = 3.5; v: TS = [za]); override; function q(a: Integer = 1): Integer; override; constructor Create(a: Integer = 4; const s: S5 = 'ds'); override; end; TC = class of T;
 R = record o: T; end;
constructor T.Create(a: Integer; const s: S5); begin writeln('T', a, s); end; constructor U.Create(a: Integer; const s: S5); begin writeln('U', a, s); inherited Create; end;
class function T.mk: T; begin result := U.Create; end; class procedure T.cv(a: Integer); begin writeln(classname, a); end;
procedure T.p(a: Integer; const s: string; const k: S5); begin writeln('T', a, s, k); end; function T.q(a: Integer): Integer; begin result := a; end; procedure T.m(const e: S5; d: Double; v: TS); begin writeln('T', e, d:0:1, za in v); end;
procedure U.p(a: Integer; const s: string; const k: S5); begin writeln('U', a, s, k); inherited p; inherited p(1); end; function U.q(a: Integer): Integer; begin result := a + inherited q; end; procedure U.m(const e: S5; d: Double; v: TS); begin writeln('U', e, d:0:1, za in v); inherited; end;
procedure T.own; var x: Integer; begin p; m; x := q; writeln(x, q, q()); self.p; self.m(); p(2); cv; end;
var o: T; i: IT; a: array[0..1] of T; z: R; c: TC; x: Integer; pp: ^T; mp: procedure(a: Integer = 5; const s: string = 'ps'; const k: S5 = 'pk') of object;
begin o := U.Create; i := o; o._AddRef; a[1] := o; z.o := o; c := U; pp := @o; mp := @o.p;
 with o do begin p; m; x := q; writeln(x, q); end;
 (o as T).p; (o as T).m; T(o).p; T(o).m; writeln((o as T).q, T(o).q, U(o).q); U(o).m; a[1].p; a[1].m; z.o.p; z.o.m; pp^.p; pp^.m; writeln(a[1].q, z.o.q, pp^.q);
 i.p; i.p(1); writeln(i.q); with i do begin p; writeln(q); end; (o as IT).p; o.own; T.mk.p; T.mk.m; with T.mk do m; c.cv; with z do o.m; with z, o do m;
 mp; mp(1); c.Create.p; c.Create(1).m; with c.Create do begin p; m; cv; end;
end.
