{ default DS, sets and constants }
{$mode objfpc}{$H+}{$M+}
uses TypInfo;
type TE = (a, b, c); TS = set of TE; const DS = [a, c]; DE = b; DI = 40 + 2;
type TA = class private F: TS; G: TE; H: Integer; published property P: TS read F write F default DS; property Q: TE read G write G default DE; property R: Integer read H write H default DI; property U: TS read F write F default [b]; end;
begin WriteLn(GetPropInfo(TA, 'P')^.Default, ' ', GetPropInfo(TA, 'Q')^.Default, ' ', GetPropInfo(TA, 'R')^.Default, ' ', GetPropInfo(TA, 'U')^.Default); end.
