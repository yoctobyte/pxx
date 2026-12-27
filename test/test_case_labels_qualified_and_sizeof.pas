{ Unit.K, TF.K, SizeOf(T) }
{$mode objfpc}{$H+}
uses SysUtils, TypInfo; type TF = class const K = 3; CH = 'x'; end; procedure P(n: Integer; c: Char; k: TTypeKind); begin case n of SysUtils.fmOpenRead: WriteLn('r'); TF.K, SizeOf(Double): WriteLn('k'); SizeOf(TF) * 2..SizeOf(TF) * 2 + 4: WriteLn('range'); else WriteLn('-'); end; case c of TF.CH: WriteLn('x'); 'a'..'c': WriteLn('abc'); end; case k of tkString, tkAString: WriteLn('s'); tkInteger: WriteLn('i'); end; end;
begin P(0, 'x', tkSString); P(3, 'a', tkInteger); P(8, 'z', tkAString); P(18, 'z', tkSet); P(1, 'b', tkSet); end.
