{ r := r, also as an element, a field, a result and through a pointer. }
program sf1;
{$mode objfpc}{$H+}
uses Variants;
type TV = record V: Variant; S: string; end; TN = record A: TV; F: array[0..1] of TV; end; TA = array[0..2] of TV; TO1 = class R: TN; L: array of TV; procedure Me; end;
var a: TV; n: TN; f: TA; d: array of TV; o: TO1; i: Integer; p: ^TV;
procedure TO1.Me; begin R := Self.R; L[0] := L[0]; with R do A := A; end;
procedure Put(var x: TV; const y: TV); begin x := y; end;
function Id(const x: TV): TV; begin Result := x; end;
begin
  a.V := 'text'; a.S := 'str'; a := a; WriteLn(a.V, a.S); Put(a, a); WriteLn(a.V, a.S); a := Id(a); WriteLn(a.V, a.S); p := @a; p^ := a; a := p^; WriteLn(a.V, a.S);
  n.A := a; n.F[1] := a; n := n; n.F[1] := n.F[1]; n.F := n.F; WriteLn(n.A.V, n.F[1].V, n.F[1].S); f[2] := a; f := f; WriteLn(f[2].V);
  SetLength(d, 3); for i := 0 to 2 do d[i] := a; d[1] := d[1]; d[2] := d[0]; WriteLn(d[1].V, d[2].V); o := TO1.Create; o.R := n; SetLength(o.L, 1); o.L[0] := a; o.Me; WriteLn(o.R.A.V, o.R.F[1].V, o.L[0].V); o.Free;
  a.V := 5; a := a; a.V := a.V + 1; WriteLn(a.V); Finalize(a); WriteLn(VarIsEmpty(a.V), a.S = '');
end.
