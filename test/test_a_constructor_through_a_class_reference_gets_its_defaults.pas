program test_a_constructor_through_a_class_reference_gets_its_defaults; {$mode objfpc}{$H+}
var kase: Integer;
type S5 = string[5]; T = class constructor Create(a: Integer = 3; const s: string = 'cs'; k: S5 = 'kk'); virtual; constructor Named(b: Integer = 8); virtual; end; TC = class of T;
 U = class(T) constructor Create(a: Integer = 4; const s: string = 'ds'; k: S5 = 'ukk'); override; end;
 H = class f: TC; function mk: T; end;
constructor T.Create(a: Integer; const s: string; k: S5); begin writeln('T', a, s, k); end; constructor T.Named(b: Integer); begin writeln('N', b); end;
constructor U.Create(a: Integer; const s: string; k: S5); begin writeln('U', a, s, k); end;
function H.mk: T; begin result := f.Create; end;
var c: TC; o: T; hh: H; a: array[0..1] of TC;
procedure main;
begin c := U; hh := H.Create; hh.f := U; a[1] := U; case kase of 0: o := c.Create; 1: c.Create; 2: c.Create.Free; 3: o := c.Create(); 4: o := c.Create(1); 5: o := c.Named; 6: o := hh.f.Create; 7: o := hh.mk; 8: o := a[1].Create; 9: o := TC(c).Create; 10: with c.Create do free; 11: with hh do o := f.Create; 12: o := U.Create; 13: writeln(c.Create <> nil); 14: a[1].Create; 15: o := TC(hh.f).Named; 16: o := hh.f.Create(2); end; end;
begin for kase := 0 to 16 do main; end.
