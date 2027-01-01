program test_enum_behind_any_pointer;
{$mode objfpc}
type TE = (ea, eb, ec); PTE = ^TE; TA = array[0..2] of TE; PTA = ^TA;
  TR = record p: ^TE; q: PTE; e: TE; end; PTR_ = ^TR;
  TC = class p: ^TE; q: PTE; function f: PTE; end;
function TC.f: PTE; begin result := q; end;
var v: TE; r: TR; a: array[0..1] of PTE; t: TA; pa: ^TA; pb: PTA; d: array of PTE; n: array of ^TE; ap: array[0..1] of ^TE; c: TC; x: ^TE; pp: ^PTE; m: array[0..1, 0..1] of PTE; s: string; pr1: PTR_;
procedure pass(p: PTE; const q: TA); begin writeln(p^, q[1]); end;
begin
  v := eb; t[0] := ec; t[1] := ea; t[2] := eb;
  r.p := @v; r.q := @v; r.e := ec; a[0] := @v; a[1] := @t[0]; pa := @t; pb := @t; setlength(d, 1); d[0] := @v; setlength(n, 1); n[0] := @v; ap[1] := @v; x := @v; pp := @a[1]; m[1, 0] := @v; pr1 := @r;
  c := TC.Create; c.p := @v; c.q := @t[0];
  writeln(x^); writeln(r.p^); writeln(r.q^); writeln(a[0]^, ' ', a[1]^); writeln(pa^[0], pb^[1]); writeln(d[0]^); writeln(n[0]^); writeln(ap[1]^);
  writeln(c.p^); writeln(c.q^); writeln(c.f^); writeln(pp^^); writeln(m[1, 0]^); writeln(pr1^.p^, pr1^.q^, pr1^.e);
  writeln(PTE(@v)^); pass(@v, t); str(r.p^, s); writeln(s); writestr(s, a[1]^, pa^[2]); writeln(s);
  writeln(r.p[0]); writeln(x[0]);
end.
