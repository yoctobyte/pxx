{ True, False, -K, K + 1, (A + B) * 2, not K as case labels. }
{$mode objfpc}{$H+}
const A = 4; B = 10; F1 = 1; F2 = 4; C0 = 'c'; Yes = True; Neg = -7;
type TE = (eA, eB, eC, eD);
function T(x: Integer): string;
begin
  case x of
    -A: Result := 'minA'; A: Result := 'A'; A + 1: Result := 'A1'; A * 2 .. B - 1: Result := 'mid'; B: Result := 'B'; (A + B) * 2: Result := '28';
    F1 or F2 + 1000: Result := 'or'; 1 shl 5, 1 shl 6: Result := 'shl'; B div 3: Result := 'div'; Neg - 1: Result := 'neg'; +2: Result := 'plus'; not 0: Result := 'not';
  else Result := '-'; end;
end;
function Bl(v: Boolean): string; begin case v of True: Result := 'T'; False: Result := 'F'; end; end;
function Bk(v: Boolean): string; begin case v of Yes: Result := 'T'; not Yes: Result := 'F'; end; end;
function Be(a, b: Integer): string; begin case a < b of True: Result := 'less'; else Result := 'not less'; end; end;
function Ch(c: Char): string; begin case c of 'a': Result := 'a'; C0: Result := 'c'; 'x'..'z': Result := 'xyz'; #10, #13: Result := 'nl'; Chr(Ord('A') + 1): Result := 'B'; else Result := '?'; end; end;
function En(e: TE): string; begin case e of eA: Result := 'A'; Succ(eA)..eC: Result := 'BC'; else Result := 'D'; end; end;
var i: Integer; e: TE; c: Char;
begin
  for i := -9 to 11 do Write(T(i), ' '); WriteLn(T(28), T(1005), T(32), T(64));
  WriteLn(Bl(True), Bl(False), Bk(True), Bk(False), Be(1, 2), Be(2, 1));
  for c in 'acyB'#10'q' do Write(Ch(c), ' '); WriteLn; for e in TE do Write(En(e)); WriteLn;
end.
