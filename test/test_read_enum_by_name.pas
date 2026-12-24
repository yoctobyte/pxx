{$mode objfpc}{$H+}
type T = (red, green, blue, black); TH = (h1 = 5, h2 = 9); TSub = green..black; TR = record n: Integer; e: T; end;
var e: T; h: TH; c: Integer; w: Word; f: Text; r: TR; a: array[0..1] of T; sb: TSub; s: string; b: Byte;
procedure V(const s: string); begin e := blue; Val(s, e, c); WriteLn('[', s, '] ', e, ' ', c); end;
begin
  V('green'); V('GREEN'); V(' green'); V('green '); V('gr'); V('greenx'); V(''); V('zzz'); V('1'); V('blaack'); V('aaa'); V('red'); Val('H2', h, c); WriteLn(Ord(h), c); Val('blue', a[1], w); WriteLn(a[1], w); b := 1; Val('12', b, c); WriteLn(b, c);
  ReadStr('blue 42', e, c); WriteLn(e, c); ReadStr(' Black  7 rest', r.e, r.n, s); WriteLn(r.e, r.n, s); ReadStr('h1', h); WriteLn(Ord(h)); ReadStr('blue', sb); WriteLn(sb);
  Assign(f, 'en.txt'); Rewrite(f); WriteLn(f, green, ' ', 5); WriteLn(f, black); Close(f); Reset(f); ReadLn(f, e, c); ReadLn(f, a[0]); Close(f); WriteLn(e, c, a[0]); Erase(f);
end.
