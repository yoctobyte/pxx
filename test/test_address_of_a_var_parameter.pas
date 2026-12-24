{$mode objfpc}{$H+}
program test_address_of_a_var_parameter;
type R = record a, b: LongInt; end; TA = array[0..2] of LongInt; TD = array of LongInt; TS = string[7];
var g: string; i: LongInt; r1: R; d: TD; a: TA; sh: TS; q: Pointer; o: TObject; ch: Char;
procedure S1(var s: AnsiString); begin Write(@s = @g, ' ', Pointer(@s) = Pointer(@g), ' '); q := @s; WriteLn(q = @g); end;
procedure S2(out s: string); begin q := @s; WriteLn('out ', q = @g); end;
procedure S3(var s: string; k: LongInt); procedure N; begin q := @s; WriteLn('nest ', q = @g); end; begin N; end;
procedure I1(var x: LongInt); begin q := @x; WriteLn('int ', q = @i); end;
procedure RR(var x: R); begin q := @x; WriteLn('rec ', q = @r1); end;
procedure DD(var x: TD); begin q := @x; WriteLn('dyn ', q = @d); end;

procedure SH1(var x: TS); begin q := @x; WriteLn('sho ', q = @sh); end;
procedure OO(var x: TObject); begin q := @x; WriteLn('obj ', q = @o); end;
procedure PP(var x: string; p: Pointer); begin WriteLn('arg ', p = @g); if x = 'zz' then PP(x, @x); end;
procedure P2(var x: string); begin PP(x, @x); end;

procedure L; var l1: string; procedure K(var z: string); begin q := @z; WriteLn('loc ', q = @l1); end; begin l1 := 'a'; K(l1); end;
begin g := 'x'; S1(g); S3(g, 1); I1(i); RR(r1); DD(d); SH1(sh); OO(o); PP(g, @g); P2(g); L; S2(g); end.
