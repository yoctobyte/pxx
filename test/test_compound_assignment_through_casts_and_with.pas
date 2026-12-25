{ a += e with cast, with-scoped and variant targets. }
{$mode objfpc}{$H+}
uses Types, Variants;
type PI = ^Integer; TO1 = class S: string; F: Integer; function Me: TO1; procedure T; end;
function TO1.Me: TO1; begin Write('<me>'); Result := Self; end; procedure TO1.T; begin S += 't'; Self.S += 'u'; with Self do S += 'w'; F += 3; end;
var v: Variant; s, t: string; i: Integer; o: TO1; ss: TStringDynArray; m: array[0..1, 0..1] of string; w: WideChar; p: Pointer;
begin v := 1; v += 2; WriteLn(Integer(v)); v := 'a'; v += 'b'; WriteLn(string(v)); v := 2.5; v *= 2; WriteLn(Double(v):0:1);
  o := TO1.Create; o.T; WriteLn(o.S, o.F); (o as TO1).S += '!'; TO1(o).S += '?'; (o).S += '.'; WriteLn(o.S); i := 1; PI(@i)^ += 4; WriteLn(i);
  m[1, 0] := 'm'; m[1][0] += 'n'; m[1, 0] += 'o'; WriteLn(m[1, 0]); SetLength(ss, 2); ss[1] += 'x'; ss[1] += ss[1] + 'y'; WriteLn(ss[1]);
  if i > 0 then s += 'a' else s += 'b'; case i of 1: s += 'c'; 6: s += 'd'; end; repeat s += 'r'; Dec(i, 3) until i <= 0; for i := 1 to 3 do s += Chr(48 + i); try s += 'T' finally s += 'F' end; WriteLn(s); t := s; t += '1'; WriteLn(s, ' ', t); s := ''; for i := 1 to 1000 do s += 'z'; WriteLn(Length(s)); o.Free;
end.
