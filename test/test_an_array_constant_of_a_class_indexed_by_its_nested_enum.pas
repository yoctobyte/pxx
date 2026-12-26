{ TA.N[TA.TK.kB]. }
{$mode objfpc} type TA = class type TK = (kA, kB, kC); const N: array[TK] of string[3] = ('a', 'b', 'c'); end; begin WriteLn(TA.N[TA.TK.kB]); end.
