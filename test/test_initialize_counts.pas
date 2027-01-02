program test_initialize_counts;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type
  TF = record n: Integer; s: string; class operator Initialize(var a: TF); class operator Finalize(var a: TF); end; PF = ^TF;
  TG = record k: Integer; f: TF; t: string; end; PG = ^TG;
  TP = record s: string; i: Integer; end; PP = ^TP;
var c: Integer;
class operator TF.Initialize(var a: TF); begin Inc(c); a.n := c; write('I', c, ' '); end;
class operator TF.Finalize(var a: TF); begin write('F', a.n, a.s, ' '); end;
var p: PF; g: PG; q: PP; m: Integer;
begin
  m := 3; GetMem(p, 3 * SizeOf(TF)); Initialize(p^, m); p[1].s := 'x'; writeln(p[2].n, '[', p[2].s, ']'); Finalize(p^, m); writeln; FreeMem(p);
  GetMem(p, SizeOf(TF)); FillChar(p^, SizeOf(TF), $55); Initialize(p^); p^.s := 'y'; Finalize(p^); writeln; FreeMem(p);
  GetMem(g, 2 * SizeOf(TG)); FillChar(g^, 2 * SizeOf(TG), $55); Initialize(g^, 2); g[1].t := 'z'; writeln(g[1].f.n, '[', g[0].t, ']', g[0].k = $55555555); Finalize(g^, 2); writeln; FreeMem(g);
  GetMem(q, 2 * SizeOf(TP)); FillChar(q^, 2 * SizeOf(TP), $55); Initialize(q^, 2); writeln('[', q[1].s, ']'); Finalize(q^, 2);
end.
