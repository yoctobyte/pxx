program test_explicit_forms_run_the_class_operators;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type
  TF = record n: Integer; s: string; class operator Initialize(var a: TF); class operator Finalize(var a: TF); end; PF = ^TF;
  TG = record k: Integer; f: TF; t: string; h: array[1..2] of TF; class operator Initialize(var a: TG); class operator Finalize(var a: TG); end; PG = ^TG;
  TM = record a: TF; z: string; end; PM = ^TM;
  TA = array[0..1] of TF; PA = ^TA;
var c: Integer; 
class operator TF.Initialize(var a: TF); begin Inc(c); a.n := c; write('I', c, '[', a.s, '] '); a.s := 'i' + Chr(48 + c mod 10); end;
class operator TF.Finalize(var a: TF); begin write('F', a.n, a.s, ' '); end;
class operator TG.Initialize(var a: TG); begin Inc(c); a.k := c; write('GI', c, '[', a.t, '] '); a.t := 'g'; end;
class operator TG.Finalize(var a: TG); begin write('GF', a.k, a.t, a.f.s, ' '); end;
var p: PF; g: PG; m: PM; q: PA;
procedure Loc; var x: TG; begin write('in '); x.k := 7; end;
begin
  write('New '); New(g); write('| '); Dispose(g); writeln;
  write('NewM '); New(m); write('| '); writeln(m^.a.s, m^.z); Dispose(m); writeln;
  write('NewA '); New(q); write('| '); writeln(q^[1].s); Dispose(q); writeln;
  write('Loc '); Loc; writeln;
  write('Init '); GetMem(g, SizeOf(TG)); FillChar(g^, SizeOf(TG), 0); Initialize(g^); write('| ', g^.t, g^.f.s, g^.h[2].s, ' '); Finalize(g^); writeln; FreeMem(g);
  write('InitM2 '); GetMem(m, 2 * SizeOf(TM)); FillChar(m^, 2 * SizeOf(TM), 0); Initialize(m^, 2); write('| ', m[1].a.s, m[1].z); Finalize(m^, 2); writeln; FreeMem(m);
  write('InitA '); GetMem(q, SizeOf(TA)); FillChar(q^, SizeOf(TA), 0); Initialize(q^); write('| '); Finalize(q^); writeln; FreeMem(q);
  write('Arr '); GetMem(p, 3 * SizeOf(TF)); FillChar(p^, 3 * SizeOf(TF), 0); InitializeArray(p, TypeInfo(TF), 3); write('| '); FinalizeArray(p, TypeInfo(TF), 3); writeln; FreeMem(p);
  write('ArrG '); GetMem(g, 2 * SizeOf(TG)); FillChar(g^, 2 * SizeOf(TG), 0); InitializeArray(g, TypeInfo(TG), 2); write('| ', g[1].t); FinalizeArray(g, TypeInfo(TG), 2); writeln; FreeMem(g);
end.
