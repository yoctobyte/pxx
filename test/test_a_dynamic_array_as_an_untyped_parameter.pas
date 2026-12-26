{ The parameter is the variable, not the data of the array. }
{$mode objfpc}{$H+}
type TA = array of Byte; TR = record A: TA; end; TF = array[0..1] of TA;
procedure M(const n: string; var x; a: Pointer); var p: ^PtrUInt; begin p := @x; WriteLn(n, ' ', p^ = PtrUInt(a), ' ', PtrUInt(p) = PtrUInt(a)); end;
procedure CC(const n: string; const x; a: Pointer); var p: ^PtrUInt; begin p := @x; WriteLn(n, ' ', p^ = PtrUInt(a), ' ', PtrUInt(p) = PtrUInt(a)); end;
procedure V(var a: TA; const b: TA; c: TA); begin M('var', a, Pointer(a)); CC('const', b, Pointer(b)); M('val', c, Pointer(c)); end;
type TC = class F: TA; procedure G; end; procedure TC.G; begin M('self', F, Pointer(F)); end;
var a: TA; r: TR; f: TF; aa: array of TA; o: TC; s: string; i: Integer;
procedure Loc; var l: TA; begin SetLength(l, 4); M('local', l, Pointer(l)); CC('clocal', l, Pointer(l)); end;
begin SetLength(a, 3); M('global', a, Pointer(a)); CC('cglobal', a, Pointer(a)); r.A := a; f[1] := a; SetLength(aa, 2); aa[1] := a; M('field', r.A, Pointer(a)); M('elem', f[1], Pointer(a)); M('dynelem', aa[1], Pointer(a)); V(a, a, a); Loc; o := TC.Create; o.F := a; o.G; M('obj', o.F, Pointer(a)); s := 'x' + 'y'; M('str', s, Pointer(s)); CC('cstr', s, Pointer(s)); M('byte', a[0], Pointer(a)); M('dd', aa, Pointer(aa));
i := 0; Move(a, i, 0); WriteLn(SizeOf(a) = SizeOf(Pointer)); end.
