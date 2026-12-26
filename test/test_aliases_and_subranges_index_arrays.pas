{ TK = TE, TS = kB..kC, TN = 3..5. }
{$mode objfpc}
type TE = (kA, kB, kC, kD); TS = kB..kC; TS2 = TS; TN = 3..5; TN2 = TN; TB2 = Boolean; TC2 = 'a'..'c'; TC3 = TC2; TG = TE;
var a: array[TS] of Integer; b: array[TS2] of Integer; c: array[TN2] of Integer; d: array[TB2] of Integer; e: array[TC3] of Integer; g: array[TG, TN2] of Byte; i: TG;
begin
  WriteLn(Low(a), High(a), ' ', Low(b), High(b), ' ', Low(c), High(c), ' ', Low(d), High(d), ' ', Low(e), High(e), ' ', Low(g), High(g), SizeOf(g));
  for i := Low(TG) to High(TG) do g[i, 4] := Ord(i); WriteLn(g[kC, 4]);
end.
